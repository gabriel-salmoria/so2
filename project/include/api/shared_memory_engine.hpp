#pragma once


#include "engine.hpp"
#include "helpers/shm_layout.hpp"
#include "helpers/traits.hpp"

class SharedMemoryEngine : public Engine {
public:
    SharedMemoryEngine(bool is_gateway = false);
    ~SharedMemoryEngine() override;

    int send(MessagePacket* buf) override;
    int receive(MessagePacket* buf) override;
    MessagePacket* alloc(Address dst, Protocol_Number prot, unsigned int size) override;
    void free(MessagePacket* buf) override;

    bool subscribe(commandType com, DataType dataType);

    DataBuffer* packet_to_buffer(MessagePacket* packet);

    // getter so the component can know  its port
    Port getPort() const;
    void SetType(DataType type) { _type = type; }

private:
    SharedMemoryLayout* _shm_layout;
    DataType _type;
    Port _my_port;
};
