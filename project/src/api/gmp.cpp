#include "api/gmp.hpp"
#include "helpers/traits.hpp"

#include <arpa/inet.h>
#include <chrono>
#include <cstring>
#include <iostream>
#include <thread>
#include <random> // Para a decisão de troca

// Construtor: Inicializa o estado e inicia a thread de gerenciamento
GMP::GMP(NIC* raw_socket_nic, std::atomic<int>* group_id_state, PTP* ptp_protocol)
    : Protocol<NIC, GMP>(raw_socket_nic, Traits<PTP>::ETHERNET_PROTOCOL_NUMBER), // Temporário, usa o ID do PTP para o construtor base
      _raw_socket_nic(raw_socket_nic),
      _group_id_state(group_id_state),
      _ptp_protocol(ptp_protocol),
      _running(true),
      _is_group_leader(false),
      _my_static_group_id(0)
{
    if (!_raw_socket_nic) {
        throw std::invalid_argument("GMP: O raw_socket_nic não pode ser nulo.");
    }
    if (!_group_id_state) {
        throw std::invalid_argument("GMP: O group_id_state não pode ser nulo.");
    }
    if (!_ptp_protocol) {
        throw std::invalid_argument("GMP: O ptp_protocol não pode ser nulo.");
    }

    _my_mac = _raw_socket_nic->address();

    // 1. Popula o mapa de líderes
    _leader_macs[0] = Ethernet::LEADER_GROUP_0;
    _leader_macs[1] = Ethernet::LEADER_GROUP_1;
    _leader_macs[2] = Ethernet::LEADER_GROUP_2;
    _leader_macs[3] = Ethernet::LEADER_GROUP_3;

    // 2. Verifica se esta VM é um líder estático
    for (const auto& pair : _leader_macs) {
        if (_my_mac == pair.second) {
            _is_group_leader = true;
            _my_static_group_id = pair.first;
            break;
        }
    }

    // 3. Define o estado inicial do grupo
    _group_id_state->store(_my_static_group_id);

    // 4. Define o mestre PTP inicial
    _ptp_protocol->setMaster(get_leader_mac(_my_static_group_id));

    // 5. Anexa-se à NIC para receber pacotes GMP
    _raw_socket_nic->attach(this, Ethernet::GMP);

    // 6. Inicia a thread de gerenciamento
    if (_is_group_leader) {
        std::cout << "[GMP] Iniciando em modo LÍDER para o grupo " << _my_static_group_id << std::endl;
        _management_thread = std::thread(&GMP::leader_loop, this);
    } else {
        std::cout << "[GMP] Iniciando em modo MEMBRO no grupo " << _my_static_group_id << std::endl;
        _management_thread = std::thread(&GMP::member_loop, this);
    }
    _management_thread.detach();
}

GMP::~GMP() {
    _running = false;
    // A thread está "detached", então não precisa de join.
}

// --- Loops de Thread ---

void GMP::leader_loop() {
    // A lógica do líder é reativa, ela acontece toda no `process()`
    // Esta thread apenas se mantém viva.
    while (_running) {
        std::this_thread::sleep_for(std::chrono::seconds(10));
    }
}

void GMP::member_loop() {
    // Gerador de números aleatórios
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> prob_dist(0, 99); // Probabilidade 0-99
    std::uniform_int_distribution<> group_choice(0, 1); // Escolha adjacente (0 ou 1)

    while (_running) {
        std::this_thread::sleep_for(std::chrono::seconds(10));

        // Probabilidade de 20% de tentar trocar de grupo
        if (prob_dist(gen) < 20) {
            int current_group = _group_id_state->load();
            int new_group_id = current_group;

            // 1. Calcular grupos adjacentes (circular)
            int adj_1 = (current_group + 1) % 4;
            int adj_2 = (current_group - 1 + 4) % 4;

            // 2. Escolher um dos adjacentes
            if (group_choice(gen) == 0) {
                new_group_id = adj_1;
            } else {
                new_group_id = adj_2;
            }

            std::cout << "[GMP] Decidido trocar do Grupo " << current_group
                      << " para o Grupo " << new_group_id << std::endl;

            // 3. (Passo 1 do User) Enviar LEAVE_NOTICE para o líder antigo
            send_packet(GROUP_LEAVE_NOTICE, get_leader_mac(current_group));

            // 4. (Passo 2 e 3 do User) "Apagar" o líder e Mudar a variável local
            // O PTP para de sincronizar temporariamente (MAC nulo)
            _ptp_protocol->setMaster(Ethernet::Address());
            _group_id_state->store(new_group_id); // CORTE ABRUPTO

            // 5. (Passo 4 do User) Enviar JOIN_REQUEST para o novo líder
            // A RawSocketEngine irá etiquetar este pacote com o *novo* group_id (new_group_id)
            send_packet(GROUP_JOIN_REQUEST, get_leader_mac(new_group_id));

            std::cout << "[GMP] Solicitação de entrada enviada para o Grupo " << new_group_id << std::endl;
        }
    }
}

// --- Lógica de Processamento de Pacotes ---

bool GMP::process(MessagePacket* packet) {
    Ethernet::Address sender_mac;
    sender_mac.init(packet->sender_mac);

    if (!packet) return false;

    // Se é um líder, responde a pedidos de JOIN
    if (_is_group_leader) {
        if (packet->data_type == GROUP_JOIN_REQUEST) {
            std::cout << "[GMP LÍDER] Recebido JOIN_REQUEST da MAC "
                      << sender_mac.to_string() << std::endl;

            

            // Envia um ACK de volta para o MAC de origem
            send_packet(GROUP_JOIN_ACK, sender_mac);
            // --- FIM DA CORREÇÃO ---
        }
        else if (packet->data_type == GROUP_LEAVE_NOTICE) {
            std::cout << "[GMP LÍDER] Recebido LEAVE_NOTICE da MAC "
                      << sender_mac.to_string() << std::endl;
        }
    }
    // Se é um membro, espera por um ACK
    else {
        if (packet->data_type == GROUP_JOIN_ACK) {
            std::cout << "[GMP MEMBRO] Recebido JOIN_ACK do novo líder!" << std::endl;

            // Define o novo mestre do PTP
            _ptp_protocol->setMaster(sender_mac);
        }
    }

    _raw_socket_nic->free(packet);
    return true; // O pacote foi processado
}

// --- Funções de Ajuda e API ---

Ethernet::Address GMP::get_leader_mac(int group_id) {
    auto it = _leader_macs.find(group_id);
    if (it != _leader_macs.end()) {
        return it->second;
    }
    return Ethernet::Address(); // Retorna MAC nulo se não encontrado
}

bool GMP::send_packet(DataType type, Ethernet::Address addr, int custom_data) {
    unsigned int payload_size = sizeof(MessagePacket);
    MessagePacket* gmp_packet = _raw_socket_nic->alloc(addr, Ethernet::GMP, payload_size);

    if (!gmp_packet) {
        std::cerr << "[GMP] Falha ao alocar buffer." << std::endl;
        return false;
    }

    gmp_packet->timestamp = now_us();
    gmp_packet->data_type = type;
    gmp_packet->data.i = custom_data; // Usado para dados, se houver

    memcpy(gmp_packet->sender_mac, _my_mac.bytes, 6);
    memcpy(gmp_packet->receiver_mac, addr.bytes, 6);
    gmp_packet->protocol = Ethernet::GMP;

    int bytes_sent = _raw_socket_nic->send(gmp_packet);
    if (bytes_sent <= 0) {
        std::cerr << "[GMP] Falha ao ENVIAR buffer." << std::endl;
    }

    _raw_socket_nic->free(gmp_packet);
    return bytes_sent > 0;
}

// Implementações mínimas da API
int GMP::send(Address& from, Address& to, const void* data, unsigned int size) {
    // A lógica do GMP não usa este método send genérico
    return -1;
}

int GMP::receive(MessagePacket* buf, Address& from, void* data, unsigned int size) {
    // A lógica é tratada em 'process()'
    return -1;
}

void GMP::free(MessagePacket* buf, Address to) {
    if (buf && _raw_socket_nic) {
        _raw_socket_nic->free(buf);
    }
}