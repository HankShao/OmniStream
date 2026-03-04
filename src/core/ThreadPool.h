
/**
 * @brief 负责管理 Sub-Reactor 线程池
 */
#ifndef OMNISTREAM_CORE_THREADPOOL_H
#define OMNISTREAM_CORE_THREADPOOL_H

#include <vector>
#include <thread>
#include <queue>
#include <functional>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include "../common/Logger.h"

namespace OmniStream {
namespace Core {

class ThreadPool {
public:
    explicit ThreadPool(int threads):mStop(false) {
        for(int i = 0; i < threads; ++i){
            mWorkers.emplace_back([this]{
                for (;;){
                    std::function<void()> task;
                    {
                        std::unique_lock<std::mutex> lock(this->mQuemtx);
                        this->mCond.wait(lock, [this]{return this->mStop || !this->mTasks.empty();});
                        if (this->mStop && this->mTasks.empty())
                        {
                            if (this->mStop)
                                LOG_INFO("ThreadPool is stop");
                            return;
                        }
                        task = std::move(this->mTasks.front()); //获取任务队列中最前面一个任务
                        this->mTasks.pop(); // 移除该任务    
                    }

                    if(task)
                        task();
                }
            });

        }
    }

    void Enqueue(std::function<void()> f){
        {
            std::unique_lock<std::mutex> lock(mQuemtx);
            mTasks.emplace(std::move(f));  //使用移动语义放入任务队列
        }
        mCond.notify_one();
    }

    ~ThreadPool() {
        mStop = true;
        mCond.notify_all();
        for (std::thread &worker:mWorkers){
            worker.join();
            LOG_INFO("threadpool worker exit!");
        }    
    }

private:
    std::vector<std::thread> mWorkers;
    std::queue<std::function<void()>> mTasks;
    std::mutex mQuemtx;
    std::condition_variable mCond;
    std::atomic<bool> mStop;

};

} // namespace Core
} // namespace OmniStream

#endif
