#include "api/rt_csvp.hpp"
#include "gateway.hpp"
#include "api/shm_layout.hpp"
#include <semaphore.h>


#include <stdexcept>
#include <sys/shm.h>
#include <iostream>
#include <fstream>

Gateway::Gateway(int gateway_id, Communicator<RT_CSVP>* comm) : Component<RT_CSVP>(gateway_id, "GATEWAY", comm) {


    std::ofstream("shmfile").close();

    key_t key = ftok("shmfile", SHARED_MEMORY_KEY);
    int shmid = shmget(key, sizeof(SharedMemoryLayout), IPC_CREAT | 0666);
    void* shm_ptr = shmat(shmid, nullptr, 0);
    shm_layout = static_cast<SharedMemoryLayout*>(shm_ptr);


    if (!this->shm_layout) {
        throw std::runtime_error("Gateway: Shared memory layout is null.");
    }

    new (this->shm_layout) SharedMemoryLayout();
    this->shm_layout->SetupMemory();
    this->isGateway = true;
}

Gateway::~Gateway() {
    // Cleanup if necessary
}

int Gateway::registerComponent() {
    for (int port = 0; port < MAX_COMPONENTS; port++) {
        if (!this->bitmap[port]) {
            this->bitmap[port] = true;
            std::cout << "[Gateway] Registering component at port " << port << std::endl;

            this->shm_layout->answerRegistration(port);

            return port;
        }
    }

    int error_id = -1;
    return error_id;
}


int Gateway::unregisterComponent(Port component_port) {
    bool isValidPort = (component_port >= 0 && component_port < MAX_COMPONENTS && this->bitmap[component_port]);
    if (!isValidPort) {
        int error_code = -1;
        return error_code;
    }


    this->bitmap[component_port] = false;

    for (DataType data : this->subscriptions[component_port]){
        this->consumers[data].remove(component_port);
    }

    int success_code = 0;
    return success_code;
}


int Gateway::registerConsumer(Port component_port, DataType dataType) {
    this->subscriptions[component_port].push_back(dataType);
    this->consumers[dataType].push_back(component_port);

    int success_code = 0;
    return success_code;
}


int Gateway::unregisterConsumer(Port component_port, DataType dataType) {
    bool isValidPort = (component_port >= 0 && component_port < MAX_COMPONENTS && this->bitmap[component_port]);
    if (!isValidPort) {
        int error_code = -1;
        return error_code;
    }

    this->subscriptions[component_port].remove(dataType);
    this->consumers[dataType].remove(component_port);

    int success_code = 1;
    return success_code;
}


int Gateway::checkMailbox() {
    GatewayRequest req = this->shm_layout->gateway_mailbox.getRequest();
    switch (req.message_type) {

        case MESSAGE_TYPE_REGISTER: {
            return this->registerComponent();
        }

        case MESSAGE_TYPE_UNREGISTER: {
            DataBuffer buffer;
            this->shm_layout->readBuffer(buffer, req.buffer_index);
            return this->unregisterComponent(buffer.port);
        }

        case MESSAGE_TYPE_SUBSCRIBE: {
            DataBuffer buffer;
            this->shm_layout->readBuffer(buffer, req.buffer_index);
            return this->registerConsumer(buffer.port, buffer.data_type);
        }

        case MESSAGE_TYPE_UNSUBSCRIBE: {
            DataBuffer buffer;
            this->shm_layout->readBuffer(buffer, req.buffer_index);
            return this->unregisterConsumer(buffer.port, buffer.data_type);
        }

        case MESSAGE_TYPE_SEND: {
            return this->handleMessageRequest(req);
        }

        default: {
            std::cerr << "[Gateway] Unknown request type: " << req.message_type << std::endl;
            return -1;
        }
    }
}

int Gateway::handleMessageRequest(GatewayRequest req) {

    std::cout << "[Gateway] Handling message request for buffer index: " << req.buffer_index << std::endl;

    DataBuffer& buffer = this->shm_layout->buffer_pool[req.buffer_index];

    DataType data_type = buffer.data_type;

    std::cout << "[Gateway] Data type: " << (int)data_type << std::endl;

    if (buffer.phys_port) {
        // do something with physical port (not implemented (i think))
        Message msg(&buffer, sizeof(buffer));
        _communicator->send(&msg);
    }

    if (this->consumers.find(data_type) == this->consumers.end()) {
        std::cerr << "[Gateway] No consumers for data type: " << (int)data_type << std::endl;
        return -1;
    }

    buffer.ref_count.store(this->consumers[data_type].size());

    for (Port consumer_port : this->consumers[data_type]) {
        this->shm_layout->mailboxes[consumer_port].sendMessage(req.buffer_index);
    }

    return 0;
}



void Gateway::initialize() {
    while (true){
        std::cout << "[Gateway] Waiting for messages..." << std::endl;
        sem_wait(&this->shm_layout->gateway_mailbox.gateway_semaphore);
        std::cout << "[Gateway] Repspondig messages..." << std::endl;
        checkMailbox();
    }
}



void Gateway::process(){

}
void Gateway::shutdown(){

}
void Gateway::handleMessage(const Message& msg){

}
