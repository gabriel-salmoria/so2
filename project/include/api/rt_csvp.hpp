#ifndef RT_CSVP_HPP
#define RT_CSVP_HPP

#include "api/protocol.hpp"
#include "api/nic.hpp"
#include <unordered_map>

#define INTERNAL_PORT 0x1000 // comunicação interna
#define EXTERNAL_PORT 0X2000 // comunicação externa


// Tipos de mensagem para roteamento
enum class MessageType {
    INTERNAL,      // Comunicação entre processos internos
    EXTERNAL,      // Comunicação com rede externa
    BROADCAST      // Broadcast interno
};

// RT_CSVP é a implementação concreta do template Protocol.
// Ele herda de Protocol<NIC>, especificando que usará a sua classe NIC.
class RT_CSVP : public Protocol<NIC> {
public:
    // O construtor passa o ponteiro da NIC para a classe base Protocol
    // e também passa o número do protocolo que ele representa, lido do Traits.


    // construtor nic unica
    RT_CSVP(NIC* nic);

    // construtor multipas nics
    RT_CSVP(NIC* nic_shared_memory, NIC* nic_raw_socket);

    ~RT_CSVP();

    // --- Implementação dos Métodos Virtuais Puros da Classe Protocol ---

    // Constrói e envia um pacote do nosso protocolo.
    int send(Address from, Address to, const void* data, unsigned int size) override;

    // Extrai dados de um buffer recebido do nosso protocolo.
    int receive(Buffer* buf, Address& from, void* data, unsigned int size) override;

    // Simplesmente chama o free do NIC
    void free(Buffer* buf);


    // Métodos para configuração de roteamento
    void set_routing_policy(MessageType type, uint16_t preferred_nic_index);
    void add_port_mapping(uint16_t port, MessageType type);
    MessageType classify_message(const Address& from, const Address& to, const void* data, unsigned int size);

    private:

    std::vector<NIC*> nics_; // lista de nics disponiveis
    NIC* default_nic_;      // nic padrão p/ compatibilidade

    // Mapeamento de políticas de roteamento
    std::unordered_map<MessageType, uint16_t> routing_policy_;
    
    // Mapeamento de portas para tipos de mensagem
    std::unordered_map<uint16_t, MessageType> port_mapping_;
    
    // Estrutura do header do protocolo
    struct Header {
        uint16_t source_port;
        uint16_t dest_port;
        uint16_t message_type; // Campo para tipo de mensagem
        uint16_t checksum;
    };
    
    // Métodos auxiliares
    NIC* select_nic_by_message_type(MessageType type);
    NIC* select_nic_by_port(uint16_t port);
    NIC* get_nic_by_index(int index);
    
    // Métodos de classificação de mensagens
    MessageType classify_by_port(uint16_t port);
    MessageType classify_by_content(const void* data, unsigned int size);
    MessageType classify_by_address(const Address& from, const Address& to);
    
    // Método para calcular checksum (opcional)
    uint16_t calculate_checksum(const void* data, unsigned int size);

};

#endif // RT_CSVP_HPP
