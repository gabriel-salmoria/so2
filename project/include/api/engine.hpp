#include "helpers/ethernet.hpp"
#include "helpers/packets.hpp"

#pragma once


class Engine {

public:

    typedef Ethernet::Address Address;
    typedef Ethernet::Protocol Protocol_Number;


    virtual ~Engine() = default;

    virtual int send(MessagePacket* buf) = 0;
    virtual int receive(MessagePacket* buf) = 0;

    virtual MessagePacket* alloc(Address dst, Protocol_Number prot, unsigned int size) = 0;
    virtual void free(MessagePacket* buf) = 0;
    virtual void block_peer(uint8_t peer_id) {}


};
