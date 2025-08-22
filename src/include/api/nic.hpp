#ifndef NIC_HPP
#define NIC_HPP

#include "ethernet.hpp"
#include "socket_engine.hpp" // Usaremos a engine concreta aqui
#include <arpa/inet.h>  // Para htons e ntohs
#include <string.h>     // Para memcpy
#include <iostream>

// Como não estamos usando Observer, a NIC não precisa ser um template complexo
// Ela pode usar a SocketEngine diretamente por enquanto.
class NIC : public Ethernet {
public:
    NIC(SocketEngine* engine);
    ~NIC();

    // Envia um quadro Ethernet
    int send(Address dest, Protocol prot, const void* data, unsigned int size);

    // Recebe um quadro Ethernet (bloqueante)
    int receive(Address& src, Protocol& prot, void* data, unsigned int max_size);

private:
    SocketEngine* _engine;  // A NIC usa uma Engine para o transporte
    Address _mac_address_source; // Endereço MAC da própria NIC, lido uma vez
};

#endif