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

#include "common/angleutils.h"
#include "common/system_utils.h"

// Controls if our threading code uses std::async or falls back to single-threaded operations.
// Note that we can't easily use std::async in UWPs due to UWP threading restrictions.
#if !defined(ANGLE_STD_ASYNC_WORKERS) && !defined(ANGLE_ENABLE_WINDOWS_UWP)
#    define ANGLE_STD_ASYNC_WORKERS 1
#endif  // !defined(ANGLE_STD_ASYNC_WORKERS) && & !defined(ANGLE_ENABLE_WINDOWS_UWP)

#if ANGLE_DELEGATE_WORKERS || ANGLE_STD_ASYNC_WORKERS
#    include <queue>
#    include <thread>
#endif  // ANGLE_DELEGATE_WORKERS || ANGLE_STD_ASYNC_WORKERS

namespace angle
{
namespace
{
std::shared_ptr<WaitableEvent> RunInline(const std::shared_ptr<WorkerTask> &task)
{
    auto waitable = std::make_shared<AsyncWaitableEvent>();
    (*task)();
    waitable->markAsReady();
    return waitable;
}
}  // anonymous namespace

class AsyncTask final : public AsyncWaitableEvent
{
  public:
    explicit AsyncTask(const std::shared_ptr<WorkerTask> &workerTask);
    ~AsyncTask() override;

    void run();
    void markAsReady();
    void runAndMarkAsReady();

  private:
    std::shared_ptr<WorkerTask> mWorkerTask;
};

class AsyncTaskWorkerPool : public WorkerThreadPool,
                            public std::enable_shared_from_this<AsyncTaskWorkerPool>
{
  public:
    // WorkerThreadPool
    std::shared_ptr<WaitableEvent> postWorkerTask(const std::shared_ptr<WorkerTask> &task) final;

    virtual void postAsyncTask(std::shared_ptr<AsyncTask> &&task) = 0;
};

// WaitableEvent implementation.
WaitableEvent::WaitableEvent()  = default;
WaitableEvent::~WaitableEvent() = default;

// AsyncWaitableEvent implementation.
void AsyncWaitableEvent::markAsReady()
{
    {
        std::lock_guard<std::mutex> lock(mMutex);
        // Using release ordering to provide synchronization to |isReady|'s acquire load, which does
        // not happen under the mutex.
        mIsReady.store(1, std::memory_order_release);
    }
    mCondition.notify_all();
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
AsyncTask::AsyncTask(const std::shared_ptr<WorkerTask> &workerTask) : mWorkerTask(workerTask)
{
    ASSERT(mWorkerTask);
}

AsyncTask::~AsyncTask()
{
    ASSERT(!mWorkerTask || !isReady());
}

void AsyncTask::run()
{
    ASSERT(mWorkerTask);

    // Note: always add an ANGLE_TRACE_EVENT* macro in the worker task.  Then the job will show up
    // in traces.
    (*mWorkerTask)();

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

class SingleThreadedWorkerPool final : public WorkerThreadPool
{
  public:
    // WorkerThreadPool
    std::shared_ptr<WaitableEvent> postWorkerTask(const std::shared_ptr<WorkerTask> &task) override;
    bool isAsync() override;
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

    std::mutex mMutex;  // Protects access to the fields in this class
    std::queue<std::shared_ptr<AsyncTask>> mTaskQueue;
};

// AsyncTaskQueue implementation.
void AsyncTaskQueue::insertTaskLocked(std::shared_ptr<AsyncTask> &&task)
{
    mTaskQueue.emplace(std::move(task));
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
            task = std::move(getNextTaskLocked());
            mTaskQueue.pop();
        }

        task->run();

        // Mark this thread as free before marking task as ready.
        freeThreadTracker->increment(1);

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
                // Only run a first task.
                const bool result = (!mWorkerPool->mTaskQueue.isEmptyLocked() && isFirstRun);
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
