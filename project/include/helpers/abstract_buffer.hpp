#pragma once
#include "ethernet.hpp" // Para os tipos de Endereço e Protocolo

// A interface que TODO o buffer no sistema deve implementar.
class AbstractBuffer {
public:
    virtual ~AbstractBuffer() = default;

    // --- Métodos para a Camada de Enlace (usados pela NIC) ---
    virtual Ethernet::Address get_destination_mac() const = 0;
    virtual Ethernet::Address get_source_mac() const = 0;
    virtual Ethernet::Protocol get_ether_type() const = 0;
    virtual long long get_timestamp() const = 0;

    virtual void set_destination_mac(const Ethernet::Address& addr) = 0;
    virtual void set_source_mac(const Ethernet::Address& addr) = 0;
    virtual void set_ether_type(Ethernet::Protocol type) = 0;
    virtual void set_timestamp(long long timestamp) = 0;

    // --- Métodos para o Payload (usados pelo Protocol e superiores) ---
    virtual void* get_payload_ptr() = 0;
    virtual unsigned int get_payload_size() const = 0;
    virtual void set_payload_size(unsigned int size) = 0;
};
