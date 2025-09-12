#include "api/rt_csvp.hpp"
#include "api/traits.hpp"
#include <arpa/inet.h> // Para htons, ntohs
#include <cstring>     // Para memcpy
#include <iostream>

// O construtor da classe filha (RT_CSVP) chama o construtor da classe base (Protocol).
// Ele passa o ponteiro da NIC e o número do protocolo obtido do Traits.hpp.


// --- Construtores ---


// construtor para uma unica NIC
RT_CSVP::RT_CSVP(NIC* nic)
    : Protocol<NIC>(nic, Traits<RT_CSVP>::ETHERNET_PROTOCOL_NUMBER)
   
{
    nics_.push_back(nic);

    //configuração das politicas de roteamento
    set_routing_policy(MessageType::INTERNAL, 0); // shared memory
    set_routing_policy(MessageType::EXTERNAL, 0); // raw socket 
    set_routing_policy(MessageType::BROADCAST, 0); // shared memory 


    std::cout << "[rt_csvp.cpp - DEBUG] RT_CSVP inicializado com NIC única." << std::endl;
}

// construtor para multiplas NICs
RT_CSVP::RT_CSVP(NIC* nic_shared_memory, NIC* nic_raw_socket)
    : Protocol<NIC>(nic_shared_memory, Traits<RT_CSVP>::ETHERNET_PROTOCOL_NUMBER)
{
    nics_.push_back(nic_shared_memory); // indice 0
    nics_.push_back(nic_raw_socket);    // indice 1

    //configuração das politicas de roteamento
    set_routing_policy(MessageType::INTERNAL, 0); // shared memory
    set_routing_policy(MessageType::EXTERNAL, 1); // raw socket 
    set_routing_policy(MessageType::BROADCAST, 0); // shared memory 


    // registra o protocolo na segunda NIC também, para poder receber pacotes dela
    nic_raw_socket->attach(this, Traits<RT_CSVP>::ETHERNET_PROTOCOL_NUMBER);

    std::cout << "[rt_csvp.cpp - DEBUG] RT_CSVP inicializado com configuração dual-NIC." << std::endl;
}
// Implementação do método de envio (top-down)
int RT_CSVP::send(Address from, Address to, const void* data, unsigned int size) {

    // 1. classifica a mensagem para determinar a rota (interna ou externa)
    MessageType message_type = classify_by_address(to);


    // 2. seleciona a NIC correta com base na política de roteamento
    NIC* select_nic = select_nic_by_message_type(message_type);
    if(!select_nic)
    {
        perror("[RT_CSVP Error] Nenhuma NIC encontrada para o tipo de mensagem.");
    }

    // 3. Aloca um buffer da NIC. O alloc da NIC já preenche o header do Ethernet.
    // O tamanho total é o do nosso header de protocolo + o payload.
    unsigned int packet_size = sizeof(Header) + size;
    Buffer* buf = select_nic->alloc(to.paddr(), Traits<RT_CSVP>::ETHERNET_PROTOCOL_NUMBER, packet_size);
    if (!buf) {
        return -1; // Falha ao alocar
    }

    // 4. Pega um ponteiro para a área de payload do frame Ethernet.
    Ethernet::Frame* frame = reinterpret_cast<Ethernet::Frame*>(buf->data());

    // 5. Constrói o nosso header de protocolo (RT_CSVP) nesse payload.
    Header* proto_header = reinterpret_cast<Header*>(frame->payload);
    proto_header->source_port = htons(from.port());
    proto_header->dest_port = htons(to.port());

    // 6. Copia os dados da aplicação (o payload final) para o espaço logo após o nosso header.
    void* payload_ptr = reinterpret_cast<void*>(proto_header + 1);
    memcpy(payload_ptr, data, size);

    // 7. Envia o buffer completo usando a NIC selecionada.
    return select_nic->send(buf);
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
    
    NIC* owner = buf->getOwner();
    owner>free(buf);
   
}

// --- Métodos Auxiliares e de Configuração ---

void RT_CSVP::set_routing_policy(MessageType type, uint16_t nic_index) {
    if (nic_index < nics_.size()) {
        routing_policy_[type] = nic_index;
    } else {
        std::cerr << "[RT_CSVP Warning] Índice de NIC inválido (" << nic_index << ") para política de roteamento." << std::endl;
    }
}

MessageType RT_CSVP::classify_by_address(const Address& to) {
    Port dest_port = to.port();

    // Roteamento com base na porta de destino
    if (dest_port >= EXTERNAL_PORT) {
        return MessageType::EXTERNAL;
    }
    // Qualquer outra porta é considerada interna
    return MessageType::INTERNAL;
}

NIC* RT_CSVP::select_nic_by_message_type(MessageType type) {
    auto it = routing_policy_.find(type);
    if (it != routing_policy_.end()) {
        uint16_t nic_index = it->second;
        if (nic_index < nics_.size()) {
            return nics_[nic_index];
        }
    }
    return nullptr; // Retorna nulo se não houver política ou o índice for inválido
}