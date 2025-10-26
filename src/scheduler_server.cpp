#include <iostream>
#include <memory>
#include <string>
#include <queue>
#include <map>
#include <mutex>
#include <thread>
#include <grpcpp/grpcpp.h>
#include "task_scheduler.grpc.pb.h"

using grpc::Server;
using grpc::ServerBuilder;
using grpc::ServerContext;
using grpc::ServerWriter;
using grpc::Status;
using taskscheduler::Task;
using taskscheduler::TaskResult;
using taskscheduler::WorkerInfo;
using taskscheduler::HealthCheckRequest;
using taskscheduler::HealthCheckResponse;
using taskscheduler::Acknowledgment;
using taskscheduler::TaskScheduler;

class TaskSchedulerService final : public TaskScheduler::Service {
private:
    std::queue<Task> task_queue_;
    std::map<std::string, WorkerInfo> registered_workers_;
    std::mutex queue_mutex_;
    std::mutex workers_mutex_;
    int task_counter_ = 0;

public:
    Status RegisterWorker(ServerContext* context, 
                         const WorkerInfo* request,
                         ServerWriter<Task>* writer) override {
        std::string worker_id = request->worker_id();
        
        {
            std::lock_guard<std::mutex> lock(workers_mutex_);
            registered_workers_[worker_id] = *request;
        }
        
        std::cout << "Worker registered: " << worker_id 
                  << " (capacity: " << request->capacity() << ")" << std::endl;
        
        while (true) {
            Task task;
            bool has_task = false;
            
            {
                std::lock_guard<std::mutex> lock(queue_mutex_);
                if (!task_queue_.empty()) {
                    task = task_queue_.front();
                    task_queue_.pop();
                    has_task = true;
                }
            }
            
            if (has_task) {
                std::cout << "Assigning task " << task.task_id() 
                         << " to worker " << worker_id << std::endl;
                
                if (!writer->Write(task)) {
                    std::cout << "Worker " << worker_id << " disconnected" << std::endl;
                    break;
                }
            } else {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
            
            if (context->IsCancelled()) {
                std::cout << "Worker " << worker_id << " cancelled connection" << std::endl;
                break;
            }
        }
        
        {
            std::lock_guard<std::mutex> lock(workers_mutex_);
            registered_workers_.erase(worker_id);
        }
        
        return Status::OK;
    }
    
    Status ReportTaskResult(ServerContext* context,
                           const TaskResult* request,
                           Acknowledgment* response) override {
        std::cout << "Task " << request->task_id() 
                  << " completed. Success: " << request->success();
        
        if (!request->success()) {
            std::cout << " Error: " << request->error_message();
        }
        std::cout << std::endl;
        
        response->set_success(true);
        response->set_message("Result received");
        return Status::OK;
    }
    
    Status HealthCheck(ServerContext* context,
                      const HealthCheckRequest* request,
                      HealthCheckResponse* response) override {
        response->set_healthy(true);
        response->set_active_tasks(0);
        return Status::OK;
    }
    
    void AddTask(const Task& task) {
        std::lock_guard<std::mutex> lock(queue_mutex_);
        task_queue_.push(task);
        std::cout << "Task added to queue: " << task.task_id() << std::endl;
    }
    
    void GenerateSampleTasks() {
        for (int i = 0; i < 20; i++) {
            Task task;
            task.set_task_id("task_" + std::to_string(++task_counter_));
            task.set_task_type("compute");
            task.set_payload("Process data batch " + std::to_string(i));
            task.set_priority(i % 3);
            
            AddTask(task);
            std::this_thread::sleep_for(std::chrono::seconds(2));
        }
    }
};

void RunServer() {
    std::string server_address("0.0.0.0:50051");
    TaskSchedulerService service;
    
    ServerBuilder builder;
    builder.AddListeningPort(server_address, grpc::InsecureServerCredentials());
    builder.RegisterService(&service);
    
    std::unique_ptr<Server> server(builder.BuildAndStart());
    std::cout << "Scheduler listening on " << server_address << std::endl;
    
    std::thread task_generator([&service]() {
        std::this_thread::sleep_for(std::chrono::seconds(2));
        service.GenerateSampleTasks();
    });
    
    server->Wait();
    task_generator.join();
}

int main() {
    RunServer();
    return 0;
}