#ifndef SOCKET_ENGINE_HPP
#define SOCKET_ENGINE_HPP

#include "api/ethernet.hpp"

#pragma once


class Engine {
public:
    virtual ~Engine() = default;

    virtual int send(const void* data, unsigned int size) = 0;
    virtual int receive(void* data, unsigned int size) = 0;
    virtual Ethernet::Address get_self_mac_address() = 0;


//private:
//    int _socket_fd;       // Var to hold integer file descriptor for the socket
//    int _interface_index; // Var to store the name of the interface index
};


#endif
