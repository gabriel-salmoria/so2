#include "api/gmp.hpp"
#include "helpers/traits.hpp"

#include <arpa/inet.h>
#include <chrono>
#include <cstring>
#include <iostream>
#include <thread>
#include <random> // Para a decisão de troca
// #include <sstream> // Removido
#include <iomanip> // Para formatar o MAC

// Construtor: Inicializa o estado e inicia a thread de gerenciamento
GMP::GMP(NIC* raw_socket_nic, std::atomic<int>* group_id_state, PTP* ptp_protocol)
    : Protocol<NIC, GMP>(raw_socket_nic, Ethernet::GMP), 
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
    _my_vm_id_str = mac_to_vm_id_str(_my_mac);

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

    // 2.5. Se NÃO for um líder, calcula o grupo inicial pela regra VM_number / 3
    if (!_is_group_leader) {
        int vm_number = static_cast<int>(_my_mac.bytes[5]);
        _my_static_group_id = (vm_number / 3) % 4; 
    }

    // 3. Define o estado inicial do grupo
    _group_id_state->store(_my_static_group_id);

    // 4. Define o mestre PTP inicial
    _ptp_protocol->setMaster(get_leader_mac(_my_static_group_id));

    // 5. Anexa-se à NIC para receber pacotes GMP
    _raw_socket_nic->attach(this, Ethernet::GMP);

    // 6. Inicia a thread de gerenciamento
    if (_is_group_leader) {
        std::cout << "[GMP] LEADER:" << _my_vm_id_str << ":INIT;GROUP=" << _my_static_group_id << std::endl;
        _management_thread = std::thread(&GMP::leader_loop, this);
    } else {
        std::cout << "[GMP] MEMBER:" << _my_vm_id_str << ":INIT;GROUP=" << _my_static_group_id << std::endl;
        // _group_history.push_back(_my_static_group_id); // Removido
        _management_thread = std::thread(&GMP::member_loop, this);
    }
    _management_thread.detach();
}

GMP::~GMP() {
    _running = false;
    // A lógica de impressão do histórico foi removida,
    // pois o destrutor pode não ser chamado.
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

        std::cout << "[GMP] MEMBER:" << _my_vm_id_str << ":CONSIDERING_CHANGE" << std::endl;

        // Probabilidade de 20% de tentar trocar de grupo
        if (prob_dist(gen) < 20) {
            std::cout << "[GMP] MEMBER:" << _my_vm_id_str << ":PROBABILITY_MET;WILL_CHANGE_GROUP" << std::endl;
            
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

            // 3. (Passo 1 do User) Enviar LEAVE_NOTICE para o líder antigo
            Ethernet::Address old_leader_mac = get_leader_mac(current_group);
            std::cout << "[GMP] MEMBER:" << _my_vm_id_str << ":SEND_LEAVE_NOTICE;OLD_LEADER=" << mac_to_vm_id_str(old_leader_mac) << std::endl;
            send_packet(GROUP_LEAVE_NOTICE, old_leader_mac);

            // 4. (Passo 2 e 3 do User) "Apagar" o líder e Mudar a variável local
            _ptp_protocol->setMaster(Ethernet::Address());
            _group_id_state->store(new_group_id); // CORTE ABRUPTO
            // _group_history.push_back(new_group_id); // Removido
            
            std::cout << "[GMP] MEMBER:" << _my_vm_id_str << ":GROUP_CHANGED;NEW_GROUP=" << new_group_id << std::endl;

            // 5. (Passo 4 do User) Enviar JOIN_REQUEST para o novo líder
            Ethernet::Address new_leader_mac = get_leader_mac(new_group_id);
            std::cout << "[GMP] MEMBER:" << _my_vm_id_str << ":SEND_JOIN_REQUEST;NEW_LEADER=" << mac_to_vm_id_str(new_leader_mac) << std::endl;
            send_packet(GROUP_JOIN_REQUEST, new_leader_mac);

        }
    }
}

// --- Lógica de Processamento de Pacotes ---

bool GMP::process(MessagePacket* packet) {
    if (!packet) return false;

    std::string sender_vm_id = mac_to_vm_id_str(packet->sender_mac);

    // Se é um líder, responde a pedidos de JOIN
    if (_is_group_leader) {
        if (packet->data_type == GROUP_JOIN_REQUEST) {
            std::cout << "[GMP] LEADER:" << _my_vm_id_str << ":MEMBER_JOINING;MEMBER=" << sender_vm_id << std::endl;
            
            // _current_members.insert(sender_vm_id); // Removido
            // _event_log.push_back("JOIN:" + sender_vm_id); // Removido

            Ethernet::Address sender_mac;
            sender_mac.init(packet->sender_mac);

            send_packet(GROUP_JOIN_ACK, sender_mac);
        }
        else if (packet->data_type == GROUP_LEAVE_NOTICE) {
            std::cout << "[GMP] LEADER:" << _my_vm_id_str << ":MEMBER_LEAVING;MEMBER=" << sender_vm_id << std::endl;

            // _current_members.erase(sender_vm_id); // Removido
            // _event_log.push_back("LEAVE:" + sender_vm_id); // Removido
        }
    }
    // Se é um membro, espera por um ACK
    else {
        if (packet->data_type == GROUP_JOIN_ACK) {
            std::cout << "[GMP] MEMBER:" << _my_vm_id_str << ":RECEIVED_JOIN_ACK;LEADER=" << sender_vm_id << std::endl;

            Ethernet::Address new_leader_mac;
            new_leader_mac.init(packet->sender_mac);
            _ptp_protocol->setMaster(new_leader_mac);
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

// Converte um MAC para um ID de VM (ex: "VM_05")
std::string GMP::mac_to_vm_id_str(const Ethernet::Address& mac) {
    return mac_to_vm_id_str(mac.bytes);
}
std::string GMP::mac_to_vm_id_str(const uint8_t* mac_bytes) {
    std::stringstream ss;
    ss << "VM_" << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(mac_bytes[5]);
    return ss.str();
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
    return -1;
}

int GMP::receive(MessagePacket* buf, Address& from, void* data, unsigned int size) {
    return -1;
}

void GMP::free(MessagePacket* buf, Address to) {
    if (buf && _raw_socket_nic) {
        _raw_socket_nic->free(buf);
    }
}