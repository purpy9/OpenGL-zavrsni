#include "JobSystem.h"

#include <thread>
#include <mutex>
#include <condition_variable>
#include <queue>
#include <vector>
#include <atomic>
#include <iostream>

namespace Mango::JobSystem {

    namespace {
        // Internal state hidden from the rest of the engine
        std::vector<std::thread> s_Workers;
        std::queue<std::function<void()>> s_JobQueue;

        std::mutex s_QueueMutex;
        std::condition_variable s_WakeCondition;
        std::condition_variable s_WaitCondition;

        std::atomic<uint32_t> s_ActiveJobs{ 0 };
        std::atomic<bool> s_IsAlive{ false };
    }

    void Initialize() {
        if (s_IsAlive) return;
        s_IsAlive = true;

        // Automatically determine how many threads the user's CPU supports
        // We subtract 1 to leave a dedicated core for the Main/Render thread.
        uint32_t numCores = std::thread::hardware_concurrency();
        uint32_t numThreads = std::max(1u, numCores - 1);

        std::cout << "[JobSystem] Initializing " << numThreads << " worker threads.\n";

        for (uint32_t i = 0; i < numThreads; ++i) {
            s_Workers.emplace_back([]() {
                // This is the infinite loop that each worker thread runs
                while (true) {
                    std::function<void()> job;

                    {
                        // Lock the queue to safely grab a job
                        std::unique_lock<std::mutex> lock(s_QueueMutex);

                        // Thread goes to sleep here until it is woken up
                        s_WakeCondition.wait(lock, []() {
                            return !s_JobQueue.empty() || !s_IsAlive;
                            });

                        // If the engine is shutting down and the queue is empty, exit the loop
                        if (!s_IsAlive && s_JobQueue.empty()) {
                            return;
                        }

                        // Grab the next job and remove it from the queue
                        job = s_JobQueue.front();
                        s_JobQueue.pop();
                    }

                    // Execute the job outside of the lock (so other threads aren't blocked)
                    job();

                    // Job is done, decrement the active job counter
                    s_ActiveJobs--;

                    // Tell the Wait() function to check if all jobs are done
                    s_WaitCondition.notify_one();
                }
                });
        }
    }

    void Execute(const std::function<void()>& job) {
        // Increment the active job counter
        s_ActiveJobs++;

        {
            // Safely push the job into the queue
            std::unique_lock<std::mutex> lock(s_QueueMutex);
            s_JobQueue.push(job);
        }

        // Wake up exactly one sleeping worker thread to handle this job
        s_WakeCondition.notify_one();
    }

    bool IsBusy() {
        // We are busy if there are jobs running or jobs waiting in the queue
        std::unique_lock<std::mutex> lock(s_QueueMutex);
        return s_ActiveJobs > 0 || !s_JobQueue.empty();
    }

    void Wait() {
        // Block the main thread until the active job count reaches zero
        std::unique_lock<std::mutex> lock(s_QueueMutex);
        s_WaitCondition.wait(lock, []() {
            return s_ActiveJobs == 0 && s_JobQueue.empty();
            });
    }

    void Shutdown() {
        if (!s_IsAlive) return;

        // Tell all threads to stop looping
        s_IsAlive = false;

        // Wake absolutely everyone up so they can see the shutdown signal and exit
        s_WakeCondition.notify_all();

        // Wait for all threads to finish their current job and terminate safely
        for (std::thread& worker : s_Workers) {
            if (worker.joinable()) {
                worker.join();
            }
        }

        s_Workers.clear();
        std::cout << "[JobSystem] Shutdown complete.\n";
    }
}