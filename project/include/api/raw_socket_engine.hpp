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

private:
    int _socket_fd;
    int _interface_index;
    
    // agora o get_self_mac_address é um método privado da Engine, pois é
    // a Engine que precisa saber os detalhes da interface de rede.
    NIC::Address get_self_mac_address(const char* interface_name);
};

#endif // RAW_SOCKET_ENGINE_HPP