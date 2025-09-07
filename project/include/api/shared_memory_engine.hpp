#ifndef SHARED_MEMORY_ENGINE_HPP
#define SHARED_MEMORY_ENGINE_HPP

#include "engine.hpp"
#include "nic.hpp"

class SharedMemoryEngine : public Engine {
public:
    SharedMemoryEngine();
    ~SharedMemoryEngine();

    int send(const void* data, unsigned int size) override;
    int receive(void* data, unsigned int size) override;
    NIC::Address get_self_mac_address() override;

private:
    int _socket_fd;
    int _interface_index;

};

#endif // SHARED_MEMORY_ENGINE_HPP
