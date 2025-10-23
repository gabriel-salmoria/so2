// Salve como: project/include/api/shm_buffer.hpp

#pragma once

#include "abstract_buffer.hpp"
#include "shm_layout.hpp" // Onde o DataBuffer está definido

// Forward declaration para a amizade (friend)
class SharedMemoryEngine; 

class ShmBufferWrapper : public AbstractBuffer {
    friend class SharedMemoryEngine;

private:
    DataBuffer* _shm_buffer_ptr; // Um ponteiro para o buffer na memória partilhada
    unsigned int _current_payload_size; // Guardamos o tamanho do payload localmente

public:
    explicit ShmBufferWrapper(DataBuffer* ptr);
    ~ShmBufferWrapper() override = default;

    // Método para re-inicializar o wrapper com um novo ponteiro.
    void init(DataBuffer* ptr);

    // --- Implementação da Interface Abstrata ---

    Ethernet::Address get_destination_mac() const override;
    void set_destination_mac(const Ethernet::Address& addr) override;

    Ethernet::Address get_source_mac() const override;
    void set_source_mac(const Ethernet::Address& addr) override;

    Ethernet::Protocol get_ether_type() const override;
    void set_ether_type(Ethernet::Protocol type) override;

    long long get_timestamp() const override;
    void set_timestamp(long long timestamp) override;

    void* get_payload_ptr() override;
    unsigned int get_payload_size() const override;
    void set_payload_size(unsigned int size) override;

private:
    /**
     * @brief Retorna um ponteiro para o DataBuffer subjacente na memória partilhada.
     * Privado para que apenas a Engine (classe amiga) o possa usar.
     */
    DataBuffer* get_underlying_buffer();
};
