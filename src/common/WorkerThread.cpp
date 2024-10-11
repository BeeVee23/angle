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

    void run();
    void markAsReady();
    void runAndMarkAsReady();

    const AsyncTaskKey &getKey() const
    {
        ASSERT(!mKey.empty());
        return mKey;
    }
    bool isSubTask() const { return mKey.size() > 1; }

    void onDependencyEventReady(uint64_t eventSerial, TaskDependencyHint hint);
    void onDependencyTaskReady(const AsyncTaskKey &key, TaskDependencyHint hint);

  protected:
    // AsyncWaitableEvent
    void notifyDependencyReady(AsyncTask *task, TaskDependencyHint hint) override;

  private:
    void handleDependencyReady(const AsyncTaskKey &key, TaskDependencyHint hint);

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

    virtual void postAsyncTask(std::shared_ptr<AsyncTask> &&task) = 0;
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
    notifyDependencyReady(task.get(), hint);
}

void AsyncWaitableEvent::notifyDependencyReady(AsyncTask *task, TaskDependencyHint hint)
{
    task->onDependencyEventReady(mSerial, hint);
}

void AsyncWaitableEvent::markAsReady()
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
        notifyDependencyReady(dependentTask.task.get(), dependentTask.hint);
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

void AsyncTask::notifyDependencyReady(AsyncTask *task, TaskDependencyHint hint)
{
    task->onDependencyTaskReady(mKey, hint);
}

void AsyncTask::onDependencyEventReady(uint64_t eventSerial, TaskDependencyHint hint)
{
    // Convert event serial into the task key.
    AsyncTaskKey key = {eventSerial};
    handleDependencyReady(key, hint);
}

void AsyncTask::onDependencyTaskReady(const AsyncTaskKey &key, TaskDependencyHint hint)
{
    handleDependencyReady(key, hint);
}

void AsyncTask::handleDependencyReady(const AsyncTaskKey &key, TaskDependencyHint hint)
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
        workerPool->postAsyncTask(shared_from_this());
    }
}

void AsyncTask::run()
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
}

void AsyncTask::markAsReady()
{
    ASSERT(!mWorkerTask);
    AsyncWaitableEvent::markAsReady();
}

void AsyncTask::runAndMarkAsReady()
{
    run();
    markAsReady();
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

    postAsyncTask(std::shared_ptr<AsyncTask>(asyncTask));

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
    void postAsyncTask(std::shared_ptr<AsyncTask> &&task) override;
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

void SingleThreadedWorkerPool::postAsyncTask(std::shared_ptr<AsyncTask> &&task)
{
    // Thread safety: This function is thread-safe because the task is run on the calling thread
    // itself.
    task->runAndMarkAsReady();
}

#if ANGLE_DELEGATE_WORKERS || ANGLE_STD_ASYNC_WORKERS

class FreeThreadTracker final : angle::NonCopyable
{
  public:
    FreeThreadTracker() = default;
    ~FreeThreadTracker() { ASSERT(getCount() == 0); }

    void increment(size_t n) { mFreeThreadCount.fetch_add(n, std::memory_order_relaxed); }
    void decrement(size_t n)
    {
        const size_t prevCount = mFreeThreadCount.fetch_sub(n, std::memory_order_relaxed);
        ASSERT(prevCount >= n);
    }
    size_t getCount() const { return mFreeThreadCount.load(std::memory_order_relaxed); }

  private:
    std::atomic<size_t> mFreeThreadCount{0};
};

// Notes: "Locked" suffix means, that the mutex MUST be locked for the entire duration of the call.

class AsyncTaskQueue final : angle::NonCopyable
{
  public:
    std::mutex &getMutex() { return mMutex; }

    void insertTaskLocked(std::shared_ptr<AsyncTask> &&task);
    size_t getSizeLocked() const { return mTaskQueue.size(); }
    bool isEmptyLocked() const { return mTaskQueue.empty(); }
    const AsyncTask &getNextTaskLocked() const;

    // Runs tasks from the |mTaskQueue| until |ensureHasNextTaskToRun| returns false.
    // Designed to be called from multiple threads.
    // |freeThreadTracker| is used to track free threads.
    // |EnsureHasNextTaskToRun| MUST be a "bool(std::unique_lock<std::mutex> *lock)" callable.
    // It ensures that there is a next task and it can be run, or returns false.  Allowed to wait on
    // the conditional variable using the passed |lock|.  The |lock| MUST be in a locked state
    // before and after the |ensureHasNextTaskToRun| call.
    template <class EnsureHasNextTaskToRun>
    void runTasks(FreeThreadTracker *freeThreadTracker,
                  EnsureHasNextTaskToRun &&ensureHasNextTaskToRun);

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
void AsyncTaskQueue::runTasks(FreeThreadTracker *freeThreadTracker,
                              EnsureHasNextTaskToRun &&ensureHasNextTaskToRun)
{
    ASSERT(freeThreadTracker != nullptr);
    while (true)
    {
        std::shared_ptr<AsyncTask> task;
        {
            std::unique_lock<std::mutex> lock(mMutex);
            // Mark this thread as busy running a task, waiting for a task, or terminated.
            freeThreadTracker->decrement(1);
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

        task->run();

        // Mark this thread as free before marking task as ready.
        freeThreadTracker->increment(1);

        // This may trigger |postAsyncTask| call in case of a dependency.  Because of the added
        // free thread above, we can avoid starting a thread unnecessarily.
        task->markAsReady();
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
    void postAsyncTask(std::shared_ptr<AsyncTask> &&task) override;

  private:
    // Thread's main loop
    void threadLoop();
    bool ensureHasNextTaskToRun(std::unique_lock<std::mutex> *lock);

    void incrementNotifiedThreadCountLocked(size_t n);
    void decrementNotifiedThreadCountLocked(size_t n);

    bool mTerminated = false;
    std::condition_variable mCondVar;  // Signals when work is available in the queue
    AsyncTaskQueue mTaskQueue;
    std::vector<std::thread> mThreads;
    size_t mDesiredThreadCount;
    FreeThreadTracker mFreeThreadTracker;
    size_t mWaitingThreadCount  = 0;
    size_t mNotifiedThreadCount = 0;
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
        ASSERT(mNotifiedThreadCount <= mWaitingThreadCount);
        incrementNotifiedThreadCountLocked(mWaitingThreadCount - mNotifiedThreadCount);
        mTerminated = true;
    }
    mCondVar.notify_all();
    for (auto &thread : mThreads)
    {
        ASSERT(thread.get_id() != std::this_thread::get_id());
        thread.join();
    }
    ASSERT(mWaitingThreadCount == 0);
    ASSERT(mNotifiedThreadCount == 0);
}

void AsyncWorkerPool::postAsyncTask(std::shared_ptr<AsyncTask> &&task)
{
    // Thread safety: This function is thread-safe because access to |mTaskQueue| is protected by
    // |mMutex|.
    {
        std::lock_guard<std::mutex> lock(mTaskQueue.getMutex());

        mTaskQueue.insertTaskLocked(std::move(task));

        // Skip notifying a thread if there are enough free threads to run all posted tasks.
        if (mFreeThreadTracker.getCount() >= mTaskQueue.getSizeLocked())
        {
            return;
        }

        // All waiting threads already notified (or not all threads are created).
        ASSERT(mNotifiedThreadCount <= mWaitingThreadCount);
        if (mNotifiedThreadCount == mWaitingThreadCount)
        {
            if (mThreads.size() < mDesiredThreadCount)
            {
                mFreeThreadTracker.increment(1);
                mThreads.emplace_back(&AsyncWorkerPool::threadLoop, this);
            }
            return;
        }

        incrementNotifiedThreadCountLocked(1);
    }
    mCondVar.notify_one();
}

void AsyncWorkerPool::threadLoop()
{
    angle::SetCurrentThreadName("ANGLE-Worker");

    mTaskQueue.runTasks(&mFreeThreadTracker,
                        [this](auto &&lock) { return ensureHasNextTaskToRun(lock); });
}

bool AsyncWorkerPool::ensureHasNextTaskToRun(std::unique_lock<std::mutex> *lock)
{
    bool isWaiting = false;
    mCondVar.wait(*lock, [this, &isWaiting] {
        const bool isConditionMet = (!mTaskQueue.isEmptyLocked() || mTerminated);
        // Start or skip waiting.
        if (!isWaiting)
        {
            if (!isConditionMet)
            {
                ++mWaitingThreadCount;
                isWaiting = true;
            }
        }
        // Filter spurious wakeups.
        else if (mNotifiedThreadCount == 0)
        {
            // When terminated, all threads MUST be notified.
            ASSERT(!mTerminated);
            return false;
        }
        // Continue or stop waiting.
        else
        {
            decrementNotifiedThreadCountLocked(1);
            if (isConditionMet)
            {
                ASSERT(mWaitingThreadCount > 0);
                --mWaitingThreadCount;
            }
        }
        return isConditionMet;
    });
    return !mTerminated;
}

void AsyncWorkerPool::incrementNotifiedThreadCountLocked(size_t n)
{
    ASSERT(mNotifiedThreadCount + n <= mWaitingThreadCount);
    // Mark the notified thread as free to prevent unecessary notifies in the future.
    mFreeThreadTracker.increment(n);
    mNotifiedThreadCount += n;
}

void AsyncWorkerPool::decrementNotifiedThreadCountLocked(size_t n)
{
    ASSERT(mNotifiedThreadCount >= n);
    // Thread was marked as free when was notified.
    mFreeThreadTracker.decrement(n);
    mNotifiedThreadCount -= n;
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
    void postAsyncTask(std::shared_ptr<AsyncTask> &&task) override;

  private:
    bool canRunNextTaskOnWorkerThreadLocked(bool isFirstTask) const;

    PlatformMethods *mPlatform;
    AsyncTaskQueue mTaskQueue;
    FreeThreadTracker mFreeThreadTracker;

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
            &mWorkerPool->mFreeThreadTracker, [this, isFirstRun = true](auto &&) mutable {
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
void DelegateWorkerPool::postAsyncTask(std::shared_ptr<AsyncTask> &&task)
{
    {
        std::lock_guard<std::mutex> lock(mTaskQueue.getMutex());

        mTaskQueue.insertTaskLocked(std::move(task));

        // Skip creating a thread if there are enough free threads to run all posted tasks and if
        // currently posted |task| can be run on one of these threads.
        if (mFreeThreadTracker.getCount() >= mTaskQueue.getSizeLocked() &&
            canRunNextTaskOnWorkerThreadLocked(false))
        {
            return;
        }

        mFreeThreadTracker.increment(1);
    }

    if (mPlatform->postWorkerTask == nullptr)
    {
        // In the unexpected case where the platform methods have been changed during execution and
        // postWorkerTask is no longer usable, simply run all tasks on the calling thread.
        mTaskQueue.runTasks(&mFreeThreadTracker,
                            [this](auto &&) { return !mTaskQueue.isEmptyLocked(); });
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
