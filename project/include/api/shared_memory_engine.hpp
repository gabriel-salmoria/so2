#ifndef SHARED_MEMORY_ENGINE_HPP
#define SHARED_MEMORY_ENGINE_HPP

#include "engine.hpp"
#include "api/shm_layout.hpp"

class SharedMemoryEngine : public Engine {
public:
    SharedMemoryEngine();
    ~SharedMemoryEngine();

    int send(const void* data, unsigned int size) override;
    int receive(void* data, unsigned int size) override;

private:
    int _interface_index;
    DataBuffer _buffer_ring[SHM_BUFFER_POOL_SIZE];
};

#endif // SHARED_MEMORY_ENGINE_HPP
