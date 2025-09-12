#include "api/rt_csvp.hpp"
#include "api/traits.hpp"
#include <arpa/inet.h> // Para htons, ntohs
#include <cstring>     // Para memcpy

// O construtor da classe filha (RT_CSVP) chama o construtor da classe base (Protocol).
// Ele passa o ponteiro da NIC e o número do protocolo obtido do Traits.hpp.
RT_CSVP::RT_CSVP(NIC* nic)
    : Protocol<NIC>(nic, Traits<RT_CSVP>::ETHERNET_PROTOCOL_NUMBER),
    default_nic_(nic)
{
    nics_.push_back(nic);

    //configuração das politicas de roteamento

    routing_policy_[MessageType::INTERNAL] = 0; // shared memory
    routing_policy_[MessageType::EXTERNAL] = 1; // raw socket 
    routing_policy_[MessageType::BROADCAST] = 0; // shared memory

    // mapeamento das portas
    port_mapping_[INTERNAL_PORT] = MessageType::INTERNAL;
    port_mapping_[EXTERNAL_PORT] = MessageType::EXTERNAL;

    stdout << "[rt_csvp.cpp - DEBUG ] RT_CSVP inicializado com NIC única" << std::endl;
}

// Implementação do método de envio (top-down)
int RT_CSVP::send(Address from, Address to, const void* data, unsigned int size) {
    // 1. Aloca um buffer da NIC. O alloc da NIC já preenche o header do Ethernet.
    // O tamanho total é o do nosso header de protocolo + o payload.
    unsigned int packet_size = sizeof(Header) + size;
    Buffer* buf = _nic->alloc(to.paddr(), Traits<RT_CSVP>::ETHERNET_PROTOCOL_NUMBER, packet_size);
    if (!buf) {
        return -1; // Falha ao alocar
    }

    // 2. Pega um ponteiro para a área de payload do frame Ethernet.
    Ethernet::Frame* frame = reinterpret_cast<Ethernet::Frame*>(buf->data());

    // 3. Constrói o nosso header de protocolo (RT_CSVP) nesse payload.
    Header* proto_header = reinterpret_cast<Header*>(frame->payload);
    proto_header->source_port = htons(from.port());
    proto_header->dest_port = htons(to.port());

    // 4. Copia os dados da aplicação (o payload final) para o espaço logo após o nosso header.
    void* payload_ptr = reinterpret_cast<void*>(proto_header + 1);
    memcpy(payload_ptr, data, size);

    // 5. Envia o buffer completo usando a NIC.
    return _nic->send(buf);
}

// Implementação do método de recebimento (utility)
int RT_CSVP::receive(Buffer* buf, Address& from, void* data, unsigned int size) {
    if (!buf || !buf->data()) {
        return -1;
    }

    // 1. Pega ponteiros para os headers do Ethernet e do nosso protocolo.
    Ethernet::Frame* frame = reinterpret_cast<Ethernet::Frame*>(buf->data());
    Header* proto_header = reinterpret_cast<Header*>(frame->payload);

    // 2. Constrói o endereço de origem completo (MAC + Porta).
    from = Address(frame->mac_source, ntohs(proto_header->source_port));

    // 3. Calcula o tamanho do payload da aplicação.
    unsigned int total_header_size = sizeof(Ethernet::Header) + sizeof(Header);
    int app_payload_size = buf->size() - total_header_size;
    if (app_payload_size < 0) {
        app_payload_size = 0;
    }

    // 4. Copia os dados da aplicação para o buffer do usuário.
    unsigned int copy_size = (app_payload_size > size) ? size : app_payload_size;
    if (copy_size > 0) {
        void* payload_ptr = reinterpret_cast<void*>(proto_header + 1);
        memcpy(data, payload_ptr, copy_size);
    }

    return copy_size;
}

// Passa para o free do NIC
void RT_CSVP::free(Buffer* buf) {
    _nic->free(buf);
}