#ifndef RAW_SOCKET_ENGINE_HPP
#define RAW_SOCKET_ENGINE_HPP

#include "engine.hpp"
#include "nic.hpp"

class RawSocketEngine : public Engine {
public:
    RawSocketEngine();
    ~RawSocketEngine();

    int send(const void* data, unsigned int size) override;
    int receive(void* data, unsigned int size) override;
    NIC::Address get_self_mac_address() override;
private:
    int _socket_fd;
    int _interface_index;

};

#endif // RAW_SOCKET_ENGINE_HPP
