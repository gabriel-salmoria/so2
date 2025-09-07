#include "api/shared_memory_engine.hpp"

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
    memset(data, 0, size);

    int bytes_read = 10;

    if (bytes_read < 0) {
        perror("Error in receiving data");
        return -1;
    }

    return bytes_read;
}
