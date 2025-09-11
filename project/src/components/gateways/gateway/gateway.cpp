#include "gateway.hpp"
#include "api/shm_layout.hpp"

#define MESSAGE_TYPE_REGISTER           0
#define MESSAGE_TYPE_UNREGISTER         1

#define MESSAGE_TYPE_SUBSCRIBE          2
#define MESSAGE_TYPE_UNSUBSCRIBE        3

#define MESSAGE_TYPE_SEND               4

template<typename Protocol>
int Gateway<Protocol>::registerComponent() {
    for (int port = 0; port < MAX_COMPONENTS; port++) {
        if (!this->bitmap[port]) {
            this->bitmap[port] = true;
            return port;
        }
    }

    int error_id = -1;
    return error_id;
}


template<typename Protocol>
int Gateway<Protocol>::unregisterComponent(Port component_port) {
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


template<typename Protocol>
int Gateway<Protocol>::registerConsumer(Port component_port, DataType dataType) {
    this->subscriptions[component_port].push_back(dataType);
    this->consumers[dataType].push_back(component_port);

    int success_code = 0;
    return success_code;
}


template<typename Protocol>
int Gateway<Protocol>::unregisterConsumer(Port component_port, DataType dataType) {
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


template<typename Protocol>
int Gateway<Protocol>::checkMailbox() {
    // gets the semaphore, checks the types of messages
}


template<typename Protocol>
int Gateway<Protocol>::handleMessage(const Message& msg) {

}


int sendMessage(const Message& msg) {

}
