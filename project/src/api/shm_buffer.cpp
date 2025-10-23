#include <stdexcept>

#include "helpers/shm_buffer.hpp"


// --- Construtor e Inicializador ---

ShmBufferWrapper::ShmBufferWrapper(DataBuffer* ptr)
    : _shm_buffer_ptr(ptr), _current_payload_size(0) {
    if (!_shm_buffer_ptr) {
        // Lançar uma exceção ou lidar com o erro é mais seguro do que permitir um ponteiro nulo.
        throw std::invalid_argument("ShmBufferWrapper: O ponteiro do DataBuffer não pode ser nulo.");
    }
}

void ShmBufferWrapper::init(DataBuffer* ptr) {
    _shm_buffer_ptr = ptr;
    // Assume-se que o tamanho do payload será definido posteriormente pela engine.
    _current_payload_size = 0;
}


// --- Implementação da Interface Abstrata ---

Ethernet::Address ShmBufferWrapper::get_destination_mac() const {
    // A memória partilhada não usa endereços MAC. Devolve um endereço vazio.
    return Ethernet::Address();
}

void ShmBufferWrapper::set_destination_mac(const Ethernet::Address& addr) {
    // Não faz nada, pois não é aplicável à memória partilhada.
    (void)addr; // Evita o aviso de "unused parameter".
}

Ethernet::Address ShmBufferWrapper::get_source_mac() const {
    // Devolve um endereço vazio.
    return Ethernet::Address();
}

void ShmBufferWrapper::set_source_mac(const Ethernet::Address& addr) {
    // Não faz nada.
    (void)addr;
}

Ethernet::Protocol ShmBufferWrapper::get_ether_type() const {
    // Deve retornar o protocolo do dado que estava no buffer, há ser multiplexado pela NIC.
    return Ethernet::RT_CSVP; // Retorna RT_CSVP como valor fixo.
}

void ShmBufferWrapper::set_ether_type(Ethernet::Protocol type) {
    // Não faz nada.
    (void)type;
}

long long ShmBufferWrapper::get_timestamp() const {
    // A memória partilhada não tem timestamp. Devolve 0.
    return 0;
}

void ShmBufferWrapper::set_timestamp(long long timestamp) {
    // Não faz nada.
    (void)timestamp;
}

void* ShmBufferWrapper::get_payload_ptr() {
    // O payload é o campo 'payload' dentro do DataBuffer.
    return _shm_buffer_ptr ? _shm_buffer_ptr->payload : nullptr;
}

unsigned int ShmBufferWrapper::get_payload_size() const {
    return _current_payload_size;
}

void ShmBufferWrapper::set_payload_size(unsigned int size) {
    _current_payload_size = size;
}

// --- Método Privado para a Engine ---

DataBuffer* ShmBufferWrapper::get_underlying_buffer() {
    return _shm_buffer_ptr;
}
