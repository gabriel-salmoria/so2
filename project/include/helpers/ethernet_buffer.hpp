#pragma once

#include "abstract_buffer.hpp"
#include "ethernet.hpp"

class EthernetFrameBuffer : public AbstractBuffer {
private:
    Ethernet::Frame _frame;
    unsigned int _current_payload_size;

public:
    EthernetFrameBuffer() : _current_payload_size(0) {}
    ~EthernetFrameBuffer() override = default;

    // --- Implementação da Interface para a Camada de Enlace ---

    Ethernet::Address get_destination_mac() const override { return _frame.mac_destination; }
    void set_destination_mac(const Ethernet::Address& addr) override { _frame.mac_destination = addr; }

    Ethernet::Address get_source_mac() const override { return _frame.mac_source; }
    void set_source_mac(const Ethernet::Address& addr) override { _frame.mac_source = addr; }

    Ethernet::Protocol get_ether_type() const override { return _frame.protocol; }
    void set_ether_type(Ethernet::Protocol type) override { _frame.protocol = type; }

    // --- Implementação da Interface para o Payload ---

    void* get_payload_ptr() override { return _frame.payload; }
    
    unsigned int get_payload_size() const override { return _current_payload_size; }
    void set_payload_size(unsigned int size) override { _current_payload_size = size; }

    // --- Método específico para a RawSocketEngine ---
    
    /**
     * @brief Fornece um ponteiro para o início do frame completo (cabeçalho + payload).
     * Necessário para a chamada de sistema sendto().
     */
    void* get_frame_ptr() { return &_frame; }
    
    /**
     * @brief Retorna o tamanho total do frame (cabeçalho + payload).
     */
    unsigned int get_frame_size() const { return sizeof(Ethernet::Header) + _current_payload_size; }
};
