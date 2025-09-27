#ifndef SHARED_MEMORY_ENGINE_HPP
#define SHARED_MEMORY_ENGINE_HPP

#include "engine.hpp"
#include "helpers/shm_layout.hpp"
#include "helpers/traits.hpp"

class SharedMemoryEngine : public Engine {
public:
    SharedMemoryEngine(bool is_gateway = false);
    ~SharedMemoryEngine() override;

    int send(Buffer buf) override;
    int receive(Buffer buf) override;
    Buffer alloc(Address dst, Protocol_Number prot, unsigned int size) override;
    void free(Buffer buf) override;

    bool subscribe(commandType com, DataType dataType);

    // getter so the component can know  its port
    Port getPort() const;
    void SetType(DataType type) { _type = type; }

private:
    SharedMemoryLayout* _shm_layout;
    DataType _type;
    Port _my_port;
};

#endif // SHARED_MEMORY_ENGINE_HPP
