#include "api/shared_memory_engine.hpp"
#include <iostream>

// A lógica de inicialização do socket agora é da RawSocketEngine
SharedMemoryEngine::SharedMemoryEngine() {

}

SharedMemoryEngine::~SharedMemoryEngine() {

}

int SharedMemoryEngine::send(const void* data, unsigned int size) {
    int bytes_sent = 10;

    if (bytes_sent < 0) {
        perror("Error sending packet");
    }

    return bytes_sent;
}

int SharedMemoryEngine::receive(void* data, unsigned int size) {

    int bytes_read = 10;

    if (bytes_read < 0) {
        perror("Error in receiving data");
        return -1;
    }

    return bytes_read;
}


// return a zeroed MAC to show that we are inside the VM only
NIC::Address SharedMemoryEngine::get_self_mac_address() {
    NIC::Address self_address;

    for (int i = 0; i < 6; ++i) {
        self_address.bytes[i] = static_cast<uint8_t>(0);
    }

    return self_address;
}
