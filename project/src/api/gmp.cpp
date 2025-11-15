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
      _my_static_group_id(0),
      _random_gen(std::random_device()()), 
      _group_key(0),    
      _my_group_key(0) 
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
            _group_key = generate_new_key();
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
        std::this_thread::sleep_for(std::chrono::microseconds(HEARTBEAT_CHECK_INTERVAL_US));
           long long now = now_us();
        std::vector<Ethernet::Address> timed_out_members;

        // Encontra membros "vencidos"
        for (auto const& [mac, last_seen] : _member_heartbeats) {
            if (now - last_seen > MEMBER_TIMEOUT_US) {
                timed_out_members.push_back(mac);
            }
        }

        // Processa a saída dos membros vencidos
        for (const auto& mac : timed_out_members) {
            std::cout << "[GMP] LEADER:" << _my_vm_id_str << ":MEMBER_TIMEOUT;MEMBER=" << mac_to_vm_id_str(mac) << std::endl;
            // Dispara a mesma lógica de notificação da Saída Explícita (Req 3)
            notify_departure(mac);
        }
   
    }
}

// agora o loop do membro envia heatbeats periodicamente
void GMP::member_loop() {
    // Gerador de números aleatórios
    std::uniform_int_distribution<> prob_dist(0, 99); // Probabilidade 0-99
    std::uniform_int_distribution<> group_choice(0, 1); // Escolha adjacente (0 ou 1)
   
    // Envia o JOIN inicial
    Ethernet::Address initial_leader_mac = get_leader_mac(_my_static_group_id);
    std::cout << "[GMP] MEMBER:" << _my_vm_id_str << ":SEND_JOIN_REQUEST;INITIAL_LEADER=" << mac_to_vm_id_str(initial_leader_mac) << std::endl;
    send_packet(GROUP_JOIN_REQUEST, initial_leader_mac);
    
    while (_running) {
        std::this_thread::sleep_for(std::chrono::microseconds(HEARTBEAT_SEND_INTERVAL_US));

        //std::cout << "[GMP] MEMBER:" << _my_vm_id_str << ":CONSIDERING_CHANGE" << std::endl;

        // Probabilidade de 20% de tentar trocar de grupo
        if (prob_dist(_random_gen) < 20) {
            std::cout << "[GMP] MEMBER:" << _my_vm_id_str << ":PROBABILITY_MET;WILL_CHANGE_GROUP" << std::endl;
            
            int current_group = _group_id_state->load();
            int new_group_id = current_group;

            // 1. Calcular grupos adjacentes (circular)
            int adj_1 = (current_group + 1) % 4;
            int adj_2 = (current_group - 1 + 4) % 4;
            new_group_id = (group_choice(_random_gen) == 0) ? adj_1 : adj_2;

            // Enviar LEAVE_NOTICE para o líder antigo (Autenticado - Req 2)
            Ethernet::Address old_leader_mac = get_leader_mac(current_group);
            std::cout << "[GMP] MEMBER:" << _my_vm_id_str << ":SEND_LEAVE_NOTICE;OLD_LEADER=" << mac_to_vm_id_str(old_leader_mac) << std::endl;
            send_packet(GROUP_LEAVE_NOTICE, old_leader_mac); // send_packet anexa a chave
          
          
            // 4. (Passo 2 e 3 do User) "Apagar" o líder e Mudar a variável local
            _ptp_protocol->setMaster(Ethernet::Address());
            _group_id_state->store(new_group_id); // CORTE ABRUPTO
            _my_group_key = 0; // Zera a chave local até receber do líder
            
            std::cout << "[GMP] MEMBER:" << _my_vm_id_str << ":GROUP_CHANGED;NEW_GROUP=" << new_group_id << std::endl;
           
           
            // Enviar JOIN_REQUEST para o novo líder (Não autenticado)
            Ethernet::Address new_leader_mac = get_leader_mac(new_group_id);
            std::cout << "[GMP] MEMBER:" << _my_vm_id_str << ":SEND_JOIN_REQUEST;NEW_LEADER=" << mac_to_vm_id_str(new_leader_mac) << std::endl;
            send_packet(GROUP_JOIN_REQUEST, new_leader_mac);

        } else{
            Ethernet::Address current_leader_mac = get_leader_mac(_group_id_state->load());
            if (current_leader_mac != Ethernet::Address() && _my_group_key != 0) { // Só envia se tiver um líder e uma chave
                // std::cout << "[GMP] MEMBER:" << _my_vm_id_str << ":SEND_HEARTBEAT" << std::endl; // (Log Opcional)
                send_packet(GROUP_MEMBER_HEARTBEAT, current_leader_mac);
            }   
        }
    }
}

// --- Lógica de Processamento de Pacotes ---

bool GMP::process(MessagePacket* packet) {
    if (!packet) return false;

    // --- VERIFICAÇÃO DO MAC (XOR) ---
    // Ignora a verificação apenas para JOIN_REQUEST (membro não tem a chave)
    // e JOIN_ACK (líder está enviando a chave).
    if (packet->data_type != GROUP_JOIN_REQUEST && packet->data_type != GROUP_JOIN_ACK) {
        
        uint32_t key = _is_group_leader ? _group_key : _my_group_key;

        // Se não temos chave, não podemos validar (acontece se o ACK se perder)
        if (key == 0) {
             std::cerr << "[GMP] " << _my_vm_id_str << ": PACOTE DESCARTADO. Não tenho chave para validar." << std::endl;
             _raw_socket_nic->free(packet);
             return true;
        }

        uint32_t expected_mac = generate_mac(packet, key);
        
        if (packet->mac != expected_mac) {
            std::cerr << "[GMP] " << _my_vm_id_str << ": PACOTE DESCARTADO. Falha na verificação do MAC (XOR)." << std::endl;
            _raw_socket_nic->free(packet);
            return true; // Pacote processado (descartado)
        }
    }

    // se o mac for válido (ou igorado), processa o pacote
    std::string sender_vm_id = mac_to_vm_id_str(packet->sender_mac);
    Ethernet::Address sender_mac;
    sender_mac.init(packet->sender_mac);


    // Se é um líder, responde a pedidos de JOIN
    if (_is_group_leader) {
        switch (packet->data_type) {

        case GROUP_JOIN_REQUEST:
            std::cout << "[GMP] LEADER:" << _my_vm_id_str << ":MEMBER_JOINING;MEMBER=" << sender_vm_id << std::endl;
            _member_heartbeats[sender_mac] = now_us();

            // _current_members.insert(sender_vm_id); // Removido
            // _event_log.push_back("JOIN:" + sender_vm_id); // Removido

            //Ethernet::Address sender_mac;
            //sender_mac.init(packet->sender_mac);

            send_packet(GROUP_JOIN_ACK, sender_mac, _group_key);
            break;
        case GROUP_LEAVE_NOTICE:
            std::cout << "[GMP] LEADER:" << _my_vm_id_str << ":MEMBER_LEAVING;MEMBER=" << sender_vm_id << std::endl;
            notify_departure(sender_mac);
            break;
        case GROUP_MEMBER_HEARTBEAT:
            _member_heartbeats[sender_mac] = now_us();
            break;
            // _current_members.erase(sender_vm_id); // Removido
            // _event_log.push_back("LEAVE:" + sender_vm_id); // Removido
        }
    }
    // Se é um membro, espera por um ACK
    else {
        switch (packet->data_type) {
            case GROUP_JOIN_ACK:
                std::cout << "[GMP] MEMBER:" << _my_vm_id_str << ":RECEIVED_JOIN_ACK;LEADER=" << sender_vm_id << std::endl;
                // (Req 1) Armazena a chave recebida
                _my_group_key = packet->data.i;
                std::cout << "[GMP] MEMBER:" << _my_vm_id_str << ":KEY_RECEIVED=0x" << std::hex << _my_group_key << std::dec << std::endl;
                // Define o mestre PTP
                _ptp_protocol->setMaster(sender_mac);
                break;
            
            case GROUP_MEMBER_LEAVE_NOTICE:
                // (Req 3) Recebe notificação de saída de um par
                uint8_t departed_id = static_cast<uint8_t>(packet->data.i);
                std::cout << "[GMP] MEMBER:" << _my_vm_id_str << ":PEER_DEPARTED;ID=" << (int)departed_id << std::endl;
                // Informa o Communicator para bloquear este par
                _raw_socket_nic->block_peer(departed_id);
                break;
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
    gmp_packet->mac = 0; // Inicializa o MAC (XOR) como 0

    // não calculamos o MAC para o JOIN_REQUEST (membro não tem chave)
    // nem para o JOIN_ACK (onde estamos ENVIANDO a chave)
    if (type != GROUP_JOIN_REQUEST && type != GROUP_JOIN_ACK) {
    uint32_t key = _is_group_leader ? _group_key : _my_group_key;
    if (key != 0) { // Só calcula se tivermos uma chave
        gmp_packet->mac = generate_mac(gmp_packet, key);
    }
}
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

uint32_t GMP::generate_new_key() {
    std::uniform_int_distribution<uint32_t> dist(1, 0xFFFFFFFF);
    return dist(_random_gen);
}

uint32_t GMP::generate_mac(MessagePacket* packet, uint32_t group_key) {
    // O campo 'data' é um union, mas estamos usando 'data.i' (4 bytes)
    // para nossas mensagens GMP.
    uint32_t data_as_int = packet->data.i;

    // Para evitar ataques de "replay", incluímos o timestamp no XOR.
    // Pegamos apenas os 32 bits inferiores do timestamp.
    uint32_t timestamp_low_32 = static_cast<uint32_t>(packet->timestamp & 0xFFFFFFFF);

    // O MAC é o XOR de tudo
    return (data_as_int ^ group_key ^ timestamp_low_32);
}

void GMP::notify_departure(const Ethernet::Address& departed_mac) {
    // Remove o membro da lista (seja por LEAVE ou TIMEOUT)
    if (_member_heartbeats.erase(departed_mac) == 0) {
        // Se .erase() retornar 0, o membro não estava na lista (talvez uma duplicata de LEAVE)
        return; 
    }

    uint8_t departed_id = departed_mac.bytes[5];

    // Itera sobre os membros RESTANTES e os notifica
    for (auto const& [member_mac, last_seen] : _member_heartbeats) {
        std::cout << "[GMP] LEADER:" << _my_vm_id_str << ":NOTIFYING " << mac_to_vm_id_str(member_mac) 
                  << " ABOUT DEPARTURE OF ID " << (int)departed_id << std::endl;
        
        // Envia o ID do membro que saiu no campo 'data.i'
        // Esta mensagem também é autenticada (Req 2)
        send_packet(GROUP_MEMBER_LEAVE_NOTICE, member_mac, static_cast<int>(departed_id));
    }
}