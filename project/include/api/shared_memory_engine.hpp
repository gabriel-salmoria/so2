#ifndef SHARED_MEMORY_ENGINE_HPP
#define SHARED_MEMORY_ENGINE_HPP

#include "engine.hpp"
#include "api/shm_layout.hpp"

class SharedMemoryEngine : public Engine {
public:
    SharedMemoryEngine();
    ~SharedMemoryEngine() override;

    int send(Buffer buf) override;
    int receive(Buffer buf) override;
    Buffer alloc(Address dst, Protocol_Number prot, unsigned int size) override;
    void free(Buffer buf) override;

    // getter so the component can know  its port
    Port getPort() const;

private:
    SharedMemoryLayout* _shm_layout;
    Port _my_port;
};

#endif // SHARED_MEMORY_ENGINE_HPP
