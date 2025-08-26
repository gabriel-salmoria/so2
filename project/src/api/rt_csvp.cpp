#include "api/rt_csvp.hpp"
#include <cstring> // Para memcpy
#include <iostream>

// Inicialização obrigatória dos membros estáticos
NIC* RT_CSVP::_nic = nullptr;
Protocol<NIC>::Observed RT_CSVP::_observed;

// O construtor recebe a instância da NIC do main e a armazena no ponteiro estático.
// Ele também chama o construtor da classe base (Protocol), que faz o attach na NIC.
RT_CSVP::RT_CSVP(NIC* nic) : Protocol<NIC>(nic) {
    _nic = nic;
    std::cout << "Protocolo RT_CSVP inicializado e attached à NIC." << std::endl;
}

RT_CSVP::~RT_CSVP() {}

// Método chamado pelo Communicator para enviar dados
int RT_CSVP::send(Address from, Address to, const void* data, unsigned int size) {
    if (!_nic) return -1;

    // 1. Aloca um buffer da NIC. O tamanho é o nosso cabeçalho + os dados da aplicação.
    unsigned int packet_size = sizeof(RT_CSVP_Header) + size;
    // O EtherType (PROTO) é pego estaticamente da classe base
    Buffer* buf = _nic->alloc(to.paddr(), PROTO, packet_size);
    if (!buf) {
        std::cerr << "RT_CSVP Error: Falha ao alocar buffer." << std::endl;
        return -1;
    }

    // 2. Prepara os cabeçalhos.
    Ethernet::Frame* frame = buf->data();
    RT_CSVP_Header* header = reinterpret_cast<RT_CSVP_Header*>(frame->payload);

    // Converte as portas para a ordem da rede (Big Endian)
    header->source_port = htons(from.port());
    header->dest_port = htons(to.port());

    // 3. Copia os dados da aplicação para o espaço logo após o nosso cabeçalho.
    void* payload_data = reinterpret_cast<void*>(header + 1);
    memcpy(payload_data, data, size);

    // 4. Envia o buffer completo pela NIC. O send da NIC irá liberar o buffer.
    return _nic->send(buf);
}

// Método chamado pela NIC (via Observer) quando um pacote chega
void RT_CSVP::update(typename NIC::Observed* obs, typename NIC::Protocol_Number prot, Buffer* buf) {
    Ethernet::Frame* frame = buf->data();
    RT_CSVP_Header* header = reinterpret_cast<RT_CSVP_Header*>(frame->payload);

    // Lê a porta de destino e converte de volta para a ordem do host
    Port dest_port = ntohs(header->dest_port);

    // Notifica o Communicator que está escutando nesta porta
    // O objeto estático _observed contém a lista de Communicators inscritos.
    bool was_delivered = _observed.notify(dest_port, buf);

    // Se nenhum Communicator estava escutando (ninguém quis o pacote),
    // nós somos responsáveis por liberar o buffer de volta para a NIC.
    if (!was_delivered) {
        _nic->free(buf);
    }
}

// Métodos chamados pelo Communicator para se inscrever/cancelar inscrição de notificações
void RT_CSVP::attach(Observer* obs, Address address) {
    _observed.attach(obs, address.port());
}

void RT_CSVP::detach(Observer* obs, Address address) {
    _observed.detach(obs, address.port());
}

// Método chamado pelo Communicator para extrair os dados de um buffer recebido
int RT_CSVP::receive(Buffer* buf, Address& from, void* data, unsigned int max_size) {
    Ethernet::Frame* frame = buf->data();
    RT_CSVP_Header* header = reinterpret_cast<RT_CSVP_Header*>(frame->payload);

    // Monta o endereço de origem completo (MAC da camada Ethernet + Porta da nossa camada)
    from = Address(frame->mac_source, ntohs(header->source_port));

    // Calcula o tamanho do payload da aplicação
    unsigned int total_header_size = sizeof(Ethernet::Header) + sizeof(RT_CSVP_Header);
    int app_payload_size = buf->size() - total_header_size;
    if (app_payload_size < 0) app_payload_size = 0;

    // Copia os dados para o buffer do usuário, respeitando o tamanho máximo
    unsigned int copy_size = (app_payload_size > max_size) ? max_size : app_payload_size;
    void* payload_data = reinterpret_cast<void*>(header + 1);
    memcpy(data, payload_data, copy_size);

    // O Communicator que chamou este método será responsável por liberar o buffer com _nic->free(buf).
    return copy_size;
}