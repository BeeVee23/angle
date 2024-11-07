//
// Copyright 2016 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// WorkerThread:
//   Task running thread for ANGLE, similar to a TaskRunner in Chromium.
//   Might be implemented differently depending on platform.
//

#include "common/WorkerThread.h"

#include "common/FixedVector.h"
#include "common/angleutils.h"
#include "common/system_utils.h"

// Controls if our threading code uses std::async or falls back to single-threaded operations.
// Note that we can't easily use std::async in UWPs due to UWP threading restrictions.
#if !defined(ANGLE_STD_ASYNC_WORKERS) && !defined(ANGLE_ENABLE_WINDOWS_UWP)
#    define ANGLE_STD_ASYNC_WORKERS 1
#endif  // !defined(ANGLE_STD_ASYNC_WORKERS) && & !defined(ANGLE_ENABLE_WINDOWS_UWP)

#if ANGLE_DELEGATE_WORKERS || ANGLE_STD_ASYNC_WORKERS
#    include <thread>
#endif  // ANGLE_DELEGATE_WORKERS || ANGLE_STD_ASYNC_WORKERS

namespace angle
{
namespace
{
std::shared_ptr<WaitableEvent> RunInline(const std::shared_ptr<WorkerTask> &task)
{
    auto waitable = std::make_shared<AsyncWaitableEvent>();
    (*task)(waitable.get());
    waitable->markAsReady();
    return waitable;
}

uint64_t GetNextEventSerial()
{
    static std::atomic<uint64_t> sSerialCounter{0};
    return (sSerialCounter.fetch_add(1, std::memory_order_relaxed) + 1);
}
}  // anonymous namespace

class AsyncTaskWorkerPool;

constexpr size_t kMaxAsyncTaskKeySize = 8;
using AsyncTaskKey                    = FixedVector<uint64_t, kMaxAsyncTaskKeySize>;

class AsyncTask final : public AsyncWaitableEvent, public std::enable_shared_from_this<AsyncTask>
{
  public:
    explicit AsyncTask(const std::shared_ptr<WorkerTask> &workerTask);
    AsyncTask(const std::shared_ptr<WorkerTask> &workerTask,
              std::shared_ptr<AsyncTaskWorkerPool> &&workerPool,
              size_t dependencyCount);
    ~AsyncTask() override;

    void runAndMarkAsReady(WorkerThreadPool *executor);

    const AsyncTaskKey &getKey() const
    {
        ASSERT(!mKey.empty());
        return mKey;
    }
    bool isSubTask() const { return mKey.size() > 1; }

    void onDependencyEventReady(uint64_t eventSerial,
                                TaskDependencyHint hint,
                                WorkerThreadPool **dependencyExecutor);
    void onDependencyTaskReady(const AsyncTaskKey &key,
                               TaskDependencyHint hint,
                               WorkerThreadPool **dependencyExecutor);

  protected:
    // AsyncWaitableEvent
    void notifyDependencyReady(AsyncTask *targetTask,
                               TaskDependencyHint hint,
                               WorkerThreadPool **dependencyExecutor) override;

  private:
    void handleDependencyReady(const AsyncTaskKey &key,
                               TaskDependencyHint hint,
                               WorkerThreadPool **dependencyExecutor);

    AsyncTaskKey mKey;
    std::shared_ptr<WorkerTask> mWorkerTask;
    std::shared_ptr<AsyncTaskWorkerPool> mWorkerPool;
    size_t mDependencyCount;
};

class AsyncTaskWorkerPool : public WorkerThreadPool,
                            public std::enable_shared_from_this<AsyncTaskWorkerPool>
{
  public:
    // WorkerThreadPool
    std::shared_ptr<WaitableEvent> postWorkerTask(const std::shared_ptr<WorkerTask> &task) override;
    std::shared_ptr<WaitableEvent> postWorkerTask(const std::shared_ptr<WorkerTask> &task,
                                                  const TaskDependencies &dependencies) final;

    virtual void postAsyncTask(std::shared_ptr<AsyncTask> &&task,
                               WorkerThreadPool **dependencyExecutor) = 0;
};

// WaitableEvent implementation.
WaitableEvent::WaitableEvent()  = default;
WaitableEvent::~WaitableEvent() = default;

// AsyncWaitableEvent implementation.
AsyncWaitableEvent::AsyncWaitableEvent() : mSerial(GetNextEventSerial()) {}

void AsyncWaitableEvent::addDependentTask(const std::shared_ptr<AsyncTask> &task,
                                          TaskDependencyHint hint)
{
    ASSERT(task);
    {
        std::lock_guard<std::mutex> lock(mMutex);
        if (!mIsReady)
        {
            // Add task inside the lock to prevent marking the event ready and therefore iterating
            // over the vector from other thread.
            mDependentTasks.emplace_back(DependentTask{task, hint});
            return;
        }
    }
    // If event is ready notify the task right away while not holding the lock.
    WorkerThreadPool *nullPool = nullptr;
    notifyDependencyReady(task.get(), hint, &nullPool);
}

void AsyncWaitableEvent::notifyDependencyReady(AsyncTask *targetTask,
                                               TaskDependencyHint hint,
                                               WorkerThreadPool **dependencyExecutor)
{
    ASSERT(dependencyExecutor != nullptr);
    targetTask->onDependencyEventReady(mSerial, hint, dependencyExecutor);
}

void AsyncWaitableEvent::markAsReady()
{
    markAsReadyImpl(nullptr);
}

void AsyncWaitableEvent::markAsReadyImpl(WorkerThreadPool *executor)
{
    ASSERT(!isReady());
    {
        std::lock_guard<std::mutex> lock(mMutex);
        // Using release ordering to provide synchronization to |isReady|'s acquire load, which does
        // not happen under the mutex.
        mIsReady.store(1, std::memory_order_release);
    }
    mCondition.notify_all();

    // Notify tasks without mutex lock, since no new tasks will be added when event is ready.
    // Also calling callbacks while holding the lock may potentially cause a deadlock.
    for (DependentTask &dependentTask : mDependentTasks)
    {
        notifyDependencyReady(dependentTask.task.get(), dependentTask.hint, &executor);
    }
    mDependentTasks.clear();
}

void AsyncWaitableEvent::wait()
{
    if (!isReady())
    {
        std::unique_lock<std::mutex> lock(mMutex);
        // Using relaxed ordering because mutex lock provides necessary synchronization.
        mCondition.wait(lock, [this] { return mIsReady.load(std::memory_order_relaxed) != 0; });
    }
}

bool AsyncWaitableEvent::isReady()
{
    // Using acquire ordering to synchronize with |markAsReady|'s release store.
    return mIsReady.load(std::memory_order_acquire) != 0;
}

// AsyncTask implementation.
AsyncTask::AsyncTask(const std::shared_ptr<WorkerTask> &workerTask)
    : mWorkerTask(workerTask), mDependencyCount(0)
{
    ASSERT(mWorkerTask);
    // Initialize key now, since it will not change.
    mKey.emplace_back(mSerial);
}

AsyncTask::AsyncTask(const std::shared_ptr<WorkerTask> &workerTask,
                     std::shared_ptr<AsyncTaskWorkerPool> &&workerPool,
                     size_t dependencyCount)
    : mWorkerTask(workerTask), mWorkerPool(std::move(workerPool)), mDependencyCount(dependencyCount)
{
    ASSERT(mWorkerTask);
    ASSERT(mWorkerPool);
    ASSERT(mDependencyCount > 0);
    // Key will be calculated later based on dependency hints.
}

AsyncTask::~AsyncTask()
{
    ASSERT(!mWorkerTask || !isReady());
}

void AsyncTask::notifyDependencyReady(AsyncTask *targetTask,
                                      TaskDependencyHint hint,
                                      WorkerThreadPool **dependencyExecutor)
{
    ASSERT(dependencyExecutor != nullptr);
    targetTask->onDependencyTaskReady(mKey, hint, dependencyExecutor);
}

void AsyncTask::onDependencyEventReady(uint64_t eventSerial,
                                       TaskDependencyHint hint,
                                       WorkerThreadPool **dependencyExecutor)
{
    // Convert event serial into the task key.
    AsyncTaskKey key = {eventSerial};
    handleDependencyReady(key, hint, dependencyExecutor);
}

void AsyncTask::onDependencyTaskReady(const AsyncTaskKey &key,
                                      TaskDependencyHint hint,
                                      WorkerThreadPool **dependencyExecutor)
{
    handleDependencyReady(key, hint, dependencyExecutor);
}

void AsyncTask::handleDependencyReady(const AsyncTaskKey &key,
                                      TaskDependencyHint hint,
                                      WorkerThreadPool **dependencyExecutor)
{
    ASSERT(!key.empty());
    bool isAllDependenciesReady = false;
    {
        std::lock_guard<std::mutex> lock(mMutex);

        ASSERT(mDependencyCount > 0);
        --mDependencyCount;
        isAllDependenciesReady = (mDependencyCount == 0);

        // Treat SubTask dependency as Normal if key is already at maximum size.
        if (hint == TaskDependencyHint::SubTask && key.size() < kMaxAsyncTaskKeySize)
        {
            if (mKey.empty())
            {
                mKey = key;
                mKey.emplace_back(mSerial);
            }
            else
            {
                AsyncTaskKey newKey = key;
                newKey.emplace_back(mSerial);
                if (newKey < mKey)
                {
                    mKey = newKey;
                }
            }
        }
        else if (mKey.empty())
        {
            if (hint != TaskDependencyHint::Deferred)
            {
                mKey.emplace_back(mSerial);
            }
            else if (isAllDependenciesReady)
            {
                mKey.emplace_back(GetNextEventSerial());
            }
        }
    }
    if (isAllDependenciesReady)
    {
        // Only single thread may be there.  Do not hold the lock to avoid potential problems when
        // calling |postAsyncTask| below and to reduce the lock scope.
        ASSERT(mWorkerPool);
        // |mWorkerPool| MUST be rest prior to posting a task, since it may be inlined.
        auto workerPool = std::move(mWorkerPool);
        workerPool->postAsyncTask(shared_from_this(), dependencyExecutor);
    }
}

void AsyncTask::runAndMarkAsReady(WorkerThreadPool *executor)
{
    ASSERT(mDependencyCount == 0);
    ASSERT(!mWorkerPool);
    ASSERT(mWorkerTask);

    // Note: always add an ANGLE_TRACE_EVENT* macro in the worker task.  Then the job will show up
    // in traces.
    (*mWorkerTask)(this);

    // Release shared_ptr<WorkerTask> before notifying the event to allow for destructor based
    // dependencies (example: anglebug.com/42267099)
    mWorkerTask.reset();
    markAsReadyImpl(executor);
}

// WorkerThreadPool implementation.
WorkerThreadPool::WorkerThreadPool()  = default;
WorkerThreadPool::~WorkerThreadPool() = default;

// AsyncTaskWorkerPool implementation.
std::shared_ptr<WaitableEvent> AsyncTaskWorkerPool::postWorkerTask(
    const std::shared_ptr<WorkerTask> &task)
{
    // Thread safety: This function is thread-safe because |postAsyncTask| is expected to be
    // thread-safe.
    auto asyncTask = std::make_shared<AsyncTask>(task);

    WorkerThreadPool *nullPool = nullptr;
    postAsyncTask(std::shared_ptr<AsyncTask>(asyncTask), &nullPool);

    return asyncTask;
}

std::shared_ptr<WaitableEvent> AsyncTaskWorkerPool::postWorkerTask(
    const std::shared_ptr<WorkerTask> &task,
    const TaskDependencies &dependencies)
{
    if (dependencies.empty())
    {
        return postWorkerTask(task);
    }

    // Thread safety: This function is thread-safe because |addDependentTask| is expected to be
    // thread-safe.
    auto asyncTask = std::make_shared<AsyncTask>(task, shared_from_this(), dependencies.size());

    // Task will call |postAsyncTask| once all dependency events are ready.
    for (const TaskDependency &dependency : dependencies)
    {
        ASSERT(dependency.event != nullptr);
        dependency.event->addDependentTask(asyncTask, dependency.hint);
    }

    return asyncTask;
}

class SingleThreadedWorkerPool final : public AsyncTaskWorkerPool
{
  public:
    // WorkerThreadPool
    // Override to avoid the |AsyncTask| overhead.
    std::shared_ptr<WaitableEvent> postWorkerTask(const std::shared_ptr<WorkerTask> &task) override;
    bool isAsync() override;

    // AsyncTaskWorkerPool
    void postAsyncTask(std::shared_ptr<AsyncTask> &&task,
                       WorkerThreadPool **dependencyExecutor) override;
};

// SingleThreadedWorkerPool implementation.
std::shared_ptr<WaitableEvent> SingleThreadedWorkerPool::postWorkerTask(
    const std::shared_ptr<WorkerTask> &task)
{
    // Thread safety: This function is thread-safe because the task is run on the calling thread
    // itself.
    return RunInline(task);
}

bool SingleThreadedWorkerPool::isAsync()
{
    return false;
}

void SingleThreadedWorkerPool::postAsyncTask(std::shared_ptr<AsyncTask> &&task,
                                             WorkerThreadPool **dependencyExecutor)
{
    // Thread safety: This function is thread-safe because the task is run on the calling thread
    // itself.
    task->runAndMarkAsReady(nullptr);
}

#if ANGLE_DELEGATE_WORKERS || ANGLE_STD_ASYNC_WORKERS

// Notes: "Locked" suffix means, that the mutex MUST be locked for the entire duration of the call.

class AsyncTaskQueue final : angle::NonCopyable
{
  public:
    std::mutex &getMutex() { return mMutex; }

    void insertTaskLocked(std::shared_ptr<AsyncTask> &&task);
    bool isEmptyLocked() const { return mTaskQueue.empty(); }
    const AsyncTask &getNextTaskLocked() const;

    // Runs tasks from the |mTaskQueue| until |ensureHasNextTaskToRun| returns false.
    // Designed to be called from multiple threads.
    // |executor| is the pool that calls this method.
    // |EnsureHasNextTaskToRun| MUST be a "bool(std::unique_lock<std::mutex> *lock)" callable.
    // It ensures that there is a next task and it can be run, or returns false.  Allowed to wait on
    // the conditional variable using the passed |lock|.  The |lock| MUST be in a locked state
    // before and after the |ensureHasNextTaskToRun| call.
    template <class EnsureHasNextTaskToRun>
    void runTasks(WorkerThreadPool *executor, EnsureHasNextTaskToRun &&ensureHasNextTaskToRun);

  private:
    std::shared_ptr<AsyncTask> &getNextTaskLocked();

    struct SharedAsyncTaskGreater
    {
        bool operator()(const std::shared_ptr<AsyncTask> &a,
                        const std::shared_ptr<AsyncTask> &b) const
        {
            return b->getKey() < a->getKey();  // Using operator less in reverse.
        }
    };

    std::mutex mMutex;  // Protects access to the fields in this class
    std::vector<std::shared_ptr<AsyncTask>> mTaskQueue;
};

// AsyncTaskQueue implementation.
void AsyncTaskQueue::insertTaskLocked(std::shared_ptr<AsyncTask> &&task)
{
    mTaskQueue.emplace_back(std::move(task));
    std::push_heap(mTaskQueue.begin(), mTaskQueue.end(), SharedAsyncTaskGreater{});
}

const AsyncTask &AsyncTaskQueue::getNextTaskLocked() const
{
    ASSERT(!isEmptyLocked());
    return *mTaskQueue.front();
}

std::shared_ptr<AsyncTask> &AsyncTaskQueue::getNextTaskLocked()
{
    ASSERT(!isEmptyLocked());
    return mTaskQueue.front();
}

template <class EnsureHasNextTaskToRun>
void AsyncTaskQueue::runTasks(WorkerThreadPool *executor,
                              EnsureHasNextTaskToRun &&ensureHasNextTaskToRun)
{
    while (true)
    {
        std::shared_ptr<AsyncTask> task;
        {
            std::unique_lock<std::mutex> lock(mMutex);
            const bool hasNextTaskToRun = ensureHasNextTaskToRun(&lock);
            ASSERT(lock.owns_lock());
            if (!hasNextTaskToRun)
            {
                return;
            }
            // |pop_heap| doesn't access first element's value, so we can move it to the |task|.
            task = std::move(getNextTaskLocked());
            std::pop_heap(mTaskQueue.begin(), mTaskQueue.end(), SharedAsyncTaskGreater{});
            mTaskQueue.pop_back();
        }

        task->runAndMarkAsReady(executor);
    }
}

#endif  // ANGLE_DELEGATE_WORKERS || ANGLE_STD_ASYNC_WORKERS

#if ANGLE_STD_ASYNC_WORKERS

class AsyncWorkerPool final : public AsyncTaskWorkerPool
{
  public:
    explicit AsyncWorkerPool(size_t numThreads);
    ~AsyncWorkerPool() override;

    // WorkerThreadPool
    bool isAsync() override;

    // AsyncTaskWorkerPool
    void postAsyncTask(std::shared_ptr<AsyncTask> &&task,
                       WorkerThreadPool **dependencyExecutor) override;

  private:
    void createThreads();

    // Thread's main loop
    void threadLoop();
    bool ensureHasNextTaskToRun(std::unique_lock<std::mutex> *lock);

    bool mTerminated = false;
    std::condition_variable mCondVar;  // Signals when work is available in the queue
    AsyncTaskQueue mTaskQueue;
    std::vector<std::thread> mThreads;
    size_t mDesiredThreadCount;
};

// AsyncWorkerPool implementation.
AsyncWorkerPool::AsyncWorkerPool(size_t numThreads) : mDesiredThreadCount(numThreads)
{
    ASSERT(numThreads != 0);
}

AsyncWorkerPool::~AsyncWorkerPool()
{
    {
        std::lock_guard<std::mutex> lock(mTaskQueue.getMutex());
        mTerminated = true;
    }
    mCondVar.notify_all();
    for (auto &thread : mThreads)
    {
        ASSERT(thread.get_id() != std::this_thread::get_id());
        thread.join();
    }
}

void AsyncWorkerPool::createThreads()
{
    if (mDesiredThreadCount == mThreads.size())
    {
        return;
    }
    ASSERT(mThreads.empty());

    for (size_t i = 0; i < mDesiredThreadCount; ++i)
    {
        mThreads.emplace_back(&AsyncWorkerPool::threadLoop, this);
    }
}

void AsyncWorkerPool::postAsyncTask(std::shared_ptr<AsyncTask> &&task,
                                    WorkerThreadPool **dependencyExecutor)
{
    ASSERT(dependencyExecutor != nullptr);
    // Thread safety: This function is thread-safe because access to |mTaskQueue| is protected by
    // |mMutex|.
    {
        std::lock_guard<std::mutex> lock(mTaskQueue.getMutex());

        mTaskQueue.insertTaskLocked(std::move(task));

        // Skip notifying a thread if this |task| may reuse the dependency task's thread
        // (because this pool is the executor of dependency that posted the |task|).
        if (this == *dependencyExecutor)
        {
            // Reset the pointer so only this |task| reuses the dependency task's thread.
            *dependencyExecutor = nullptr;
            return;
        }

        // Lazily create the threads on first task
        createThreads();
    }
    mCondVar.notify_one();
}

void AsyncWorkerPool::threadLoop()
{
    angle::SetCurrentThreadName("ANGLE-Worker");

    mTaskQueue.runTasks(this, [this](auto &&lock) { return ensureHasNextTaskToRun(lock); });
}

bool AsyncWorkerPool::ensureHasNextTaskToRun(std::unique_lock<std::mutex> *lock)
{
    mCondVar.wait(*lock, [this] { return !mTaskQueue.isEmptyLocked() || mTerminated; });
    return !mTerminated;
}

bool AsyncWorkerPool::isAsync()
{
    return true;
}

#endif  // ANGLE_STD_ASYNC_WORKERS

#if ANGLE_DELEGATE_WORKERS

class DelegateWorkerPool final : public AsyncTaskWorkerPool
{
  public:
    explicit DelegateWorkerPool(PlatformMethods *platform) : mPlatform(platform) {}
    ~DelegateWorkerPool() override;

    // WorkerThreadPool
    bool isAsync() override;

    // AsyncTaskWorkerPool
    void postAsyncTask(std::shared_ptr<AsyncTask> &&task,
                       WorkerThreadPool **dependencyExecutor) override;

  private:
    bool canRunNextTaskOnWorkerThreadLocked(bool isFirstTask) const;

    PlatformMethods *mPlatform;
    AsyncTaskQueue mTaskQueue;

    friend class DelegateWorkerThread;
};

// Represents a delegate worker thread that will call the |runTasks| method.
class DelegateWorkerThread final : angle::NonCopyable
{
  public:
    DelegateWorkerThread(std::shared_ptr<DelegateWorkerPool> &&workerPool)
        : mWorkerPool(std::move(workerPool))
    {}

    static void RunTasks(void *userData)
    {
        auto worker = static_cast<DelegateWorkerThread *>(userData);
        worker->runTasks();

        // Delete the worker after its execution.
        delete worker;
    }

  private:
    ~DelegateWorkerThread() = default;

    void runTasks()
    {
        mWorkerPool->mTaskQueue.runTasks(
            mWorkerPool.get(), [this, isFirstRun = true](auto &&) mutable {
                // Only run a task if it is allowed by a worker pool.
                const bool result = (!mWorkerPool->mTaskQueue.isEmptyLocked() &&
                                     mWorkerPool->canRunNextTaskOnWorkerThreadLocked(isFirstRun));
                isFirstRun        = false;
                return result;
            });
    }

    std::shared_ptr<DelegateWorkerPool> mWorkerPool;
};

// DelegateWorkerPool implementation.
DelegateWorkerPool::~DelegateWorkerPool()
{
    // No lock because all threads MUST not be running at this point.
    ASSERT(mTaskQueue.isEmptyLocked());
}

ANGLE_NO_SANITIZE_CFI_ICALL
void DelegateWorkerPool::postAsyncTask(std::shared_ptr<AsyncTask> &&task,
                                       WorkerThreadPool **dependencyExecutor)
{
    ASSERT(dependencyExecutor != nullptr);
    {
        std::lock_guard<std::mutex> lock(mTaskQueue.getMutex());

        mTaskQueue.insertTaskLocked(std::move(task));

        // Skip creating a thread if this |task| may reuse the dependency task's thread
        // (because this pool is the executor of dependency that posted the |task| and a worker
        // thread can run it).
        if (this == *dependencyExecutor && canRunNextTaskOnWorkerThreadLocked(false))
        {
            // Reset the pointer so only this |task| reuses the dependency task's thread.
            *dependencyExecutor = nullptr;
            return;
        }
    }

    if (mPlatform->postWorkerTask == nullptr)
    {
        // In the unexpected case where the platform methods have been changed during execution and
        // postWorkerTask is no longer usable, simply run all tasks on the calling thread.
        mTaskQueue.runTasks(this, [this](auto &&) { return !mTaskQueue.isEmptyLocked(); });
        return;
    }

    // Thread safety: This function is thread-safe because the |postWorkerTask| platform method is
    // expected to be thread safe.  For Chromium, that forwards the call to the |TaskTracker| class
    // in base/task/thread_pool/task_tracker.h which is thread-safe.

    // The worker will be deleted by DelegateWorkerThread::RunTasks(...) after its execution.
    auto worker =
        new DelegateWorkerThread(static_pointer_cast<DelegateWorkerPool>(shared_from_this()));
    mPlatform->postWorkerTask(mPlatform, DelegateWorkerThread::RunTasks, worker);
}

bool DelegateWorkerPool::canRunNextTaskOnWorkerThreadLocked(bool isFirstTask) const
{
    ASSERT(!mTaskQueue.isEmptyLocked());
    // Always run a first task or if it is a sub-task.
    return isFirstTask || mTaskQueue.getNextTaskLocked().isSubTask();
}

bool DelegateWorkerPool::isAsync()
{
    return mPlatform->postWorkerTask != nullptr;
}

#endif  // ANGLE_DELEGATE_WORKERS

// static
std::shared_ptr<WorkerThreadPool> WorkerThreadPool::Create(size_t numThreads,
                                                           PlatformMethods *platform)
{
    const bool multithreaded = numThreads != 1;
    std::shared_ptr<WorkerThreadPool> pool(nullptr);

#if ANGLE_DELEGATE_WORKERS
    const bool hasPostWorkerTaskImpl = platform->postWorkerTask != nullptr;
    if (hasPostWorkerTaskImpl && multithreaded)
    {
        pool = std::shared_ptr<WorkerThreadPool>(new DelegateWorkerPool(platform));
    }
#endif
#if ANGLE_STD_ASYNC_WORKERS
    if (!pool && multithreaded)
    {
        pool = std::shared_ptr<WorkerThreadPool>(new AsyncWorkerPool(
            numThreads == 0 ? std::thread::hardware_concurrency() : numThreads));
    }
#endif
    if (!pool)
    {
        return std::shared_ptr<WorkerThreadPool>(new SingleThreadedWorkerPool());
    }
    return pool;
}
}  // namespace angle
