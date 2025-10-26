#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <chrono>
#include <grpcpp/grpcpp.h>
#include "task_scheduler.grpc.pb.h"

using grpc::Channel;
using grpc::ClientContext;
using grpc::ClientReader;
using grpc::Status;
using taskscheduler::Task;
using taskscheduler::TaskResult;
using taskscheduler::WorkerInfo;
using taskscheduler::Acknowledgment;
using taskscheduler::TaskScheduler;

class WorkerClient {
private:
    std::unique_ptr<TaskScheduler::Stub> stub_;
    std::string worker_id_;
    
public:
    WorkerClient(std::shared_ptr<Channel> channel, std::string worker_id)
        : stub_(TaskScheduler::NewStub(channel)), worker_id_(worker_id) {}
    
    TaskResult ExecuteTask(const Task& task) {
        std::cout << "[" << worker_id_ << "] Executing task: " 
                  << task.task_id() << std::endl;
        std::cout << "[" << worker_id_ << "] Payload: " 
                  << task.payload() << std::endl;
        
        int sleep_time = 1 + (rand() % 3);
        std::this_thread::sleep_for(std::chrono::seconds(sleep_time));
        
        TaskResult result;
        result.set_task_id(task.task_id());
        result.set_success(true);
        result.set_result("Processed successfully in " + std::to_string(sleep_time) + "s");
        
        return result;
    }
    
    void Start() {
        WorkerInfo info;
        info.set_worker_id(worker_id_);
        info.set_hostname("localhost");
        info.set_capacity(5);
        
        ClientContext context;
        std::unique_ptr<ClientReader<Task>> reader(
            stub_->RegisterWorker(&context, info));
        
        std::cout << "[" << worker_id_ << "] Registered with scheduler" << std::endl;
        
        Task task;
        while (reader->Read(&task)) {
            TaskResult result = ExecuteTask(task);
            ReportResult(result);
        }
        
        Status status = reader->Finish();
        if (!status.ok()) {
            std::cout << "[" << worker_id_ << "] RPC failed: " 
                     << status.error_message() << std::endl;
        }
    }
    
    void ReportResult(const TaskResult& result) {
        ClientContext context;
        Acknowledgment ack;
        
        Status status = stub_->ReportTaskResult(&context, result, &ack);
        
        if (status.ok()) {
            std::cout << "[" << worker_id_ << "] Result reported for task: " 
                     << result.task_id() << std::endl;
        } else {
            std::cout << "[" << worker_id_ << "] Failed to report result" << std::endl;
        }
    }
};

int main(int argc, char** argv) {
    std::string worker_id = "worker_1";
    if (argc > 1) {
        worker_id = argv[1];
    }
    
    std::string server_address("localhost:50051");
    
    WorkerClient worker(
        grpc::CreateChannel(server_address, grpc::InsecureChannelCredentials()),
        worker_id
    );
    
    worker.Start();
    
    return 0;
}