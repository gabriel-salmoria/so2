#ifndef SOCKET_ENGINE_HPP
#define SOCKET_ENGINE_HPP

#include "api/ethernet.hpp"
#include "api/buffer.hpp"

#pragma once


class Engine {

public:

    typedef Ethernet::Address Address;
    typedef Ethernet::Protocol Protocol_Number;
    typedef Buffer<Ethernet::Frame> Buffer;


    virtual ~Engine() = default;

    virtual int send(const void* data, unsigned int size) = 0;
    virtual int receive(void* data, unsigned int size) = 0;

    virtual Buffer* alloc(Address dst, Protocol_Number prot, unsigned int size) = 0;
    virtual void free(Buffer* buf) = 0;

};


#endif
