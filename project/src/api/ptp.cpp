#include "api/ptp.hpp"
#include "helpers/traits.hpp"

#include <arpa/inet.h>
#include <chrono>
#include <cstring>
#include <iostream>
#include <thread>
#include <sys/timex.h>  // Para adjtimex()
#include <stdio.h>      // Para perror()
#include <cstring>      // Para std::memset()
#include <iostream>

#include <sys/timex.h>

#include "helpers/packets.hpp"

// Valor padrão do mestre, usado apenas na inicialização
const Ethernet::Address INITIAL_MASTER_MAC{{0x52, 0x54, 0x00, 0x12, 0x34, 0x00}};

// This constructor is only attached to the raw socket NIC.
PTP::PTP(NIC* raw_socket_nic)
    : Protocol<NIC, PTP>(raw_socket_nic, Traits<PTP>::ETHERNET_PROTOCOL_NUMBER),
      _raw_socket_nic(raw_socket_nic),
      _sync_data(),
      last_msg_timestamp(0),
      have_synced(false),
      _current_master_mac(INITIAL_MASTER_MAC) // Inicializa o mestre
{

    if (!_raw_socket_nic) {
        throw std::invalid_argument("SPTP: The raw_socket_nic cannot be null.");
    }


    my_mac = _raw_socket_nic->address();
    _raw_socket_nic->attach(this, Ethernet::PTP);

    bool am_i_a_leader = false;
    if (my_mac == Ethernet::LEADER_GROUP_0 || 
        my_mac == Ethernet::LEADER_GROUP_1 ||
        my_mac == Ethernet::LEADER_GROUP_2 ||
        my_mac == Ethernet::LEADER_GROUP_3) {
        am_i_a_leader = true;
    }

    // O mestre PTP inicial DEVE ser o líder do grupo inicial desta VM.
    // (Calcula o grupo inicial exatamente como o GMP faz)
    int my_initial_group = 0;
    if (am_i_a_leader) {
        if (my_mac == Ethernet::LEADER_GROUP_1) my_initial_group = 1;
        else if (my_mac == Ethernet::LEADER_GROUP_2) my_initial_group = 2;
        else if (my_mac == Ethernet::LEADER_GROUP_3) my_initial_group = 3;
    } else {
        int vm_number = static_cast<int>(my_mac.bytes[5]);
        my_initial_group = (vm_number / 3) % 4;
    }
    
    // Define o mestre PTP inicial para o líder do meu próprio grupo
    if (my_initial_group == 0) _current_master_mac = Ethernet::LEADER_GROUP_0;
    else if (my_initial_group == 1) _current_master_mac = Ethernet::LEADER_GROUP_1;
    else if (my_initial_group == 2) _current_master_mac = Ethernet::LEADER_GROUP_2;
    else if (my_initial_group == 3) _current_master_mac = Ethernet::LEADER_GROUP_3;


    if (am_i_a_leader) {
        std::cout << "[SPTP] Iniciando em modo MESTRE." << std::endl;
        this->is_master = true;
        periodic_sync_thread = std::thread(&PTP::master_sync, this);

    }
    else {
        std::cout << "[SPTP] Iniciando em modo ESCRAVO. Sincronizando com " << _current_master_mac.to_string() << std::endl;
        this->is_master = false;
        periodic_sync_thread = std::thread(&PTP::slave_sync, this);
    }

    scramble_time();

    periodic_sync_thread.detach();
}

PTP::~PTP() {

    if (periodic_sync_thread.joinable()) {
         periodic_sync_thread.detach();
    }
}

void PTP::scramble_time(){
    // do not change time if is master.
    if (this->is_master) return;


    struct timeval tv;
    gettimeofday(&tv, NULL);

    srand(time(NULL) ^ getpid());

    long long offset;
    if (rand() % 2)
        offset = (rand() % 300001) + 300'000;
    else
        offset = -((rand() % 300001) + 300'000);

    tv.tv_usec += offset;
    while (tv.tv_usec < 0) { tv.tv_sec--; tv.tv_usec += 1000000; }
    while (tv.tv_usec >= 1000000) { tv.tv_sec++; tv.tv_usec -= 1000000; }

    if (settimeofday(&tv, NULL) != 0)
        perror("settimeofday");
    else
        printf("[BOOT] clock offset applied (%lld us)\n", offset);

}

bool PTP::send_packet(DataType type, Ethernet::Address addr, int id){
    unsigned int payload_size = sizeof(MessagePacket);

    MessagePacket* sync_packet = _raw_socket_nic->alloc(
        addr,
        Ethernet::PTP,
        payload_size
    );

    if (!sync_packet) {
        std::cerr << "[PTP] Falha ao alocar buffer." << std::endl;
        return 0;
    }

    // 3. Preenche a struct
    long long t1_sender_timestamp_cA = now_us();
    sync_packet->timestamp = t1_sender_timestamp_cA;
    sync_packet->data_type = type;
    sync_packet->data.i = id;

    memcpy(sync_packet->sender_mac, my_mac.bytes, 6);
    memcpy(sync_packet->receiver_mac, addr.bytes, 6);

    sync_packet->protocol = Ethernet::PTP;


    int bytes_sent = _raw_socket_nic->send(sync_packet);

    if (bytes_sent <= 0) {
        std::cerr << "[PTP] Falha ao ENVIAR buffer." << std::endl;
    }

    _raw_socket_nic->free(sync_packet);

    return 1;
}


void PTP::master_sync() {
    std::cout << "[SPTP Mestre] Thread 'MasterSync' iniciada." << std::endl;

    long long master_period_us = 200'000;
    int message_counter = 1;
    int message_end = 40;

    while (true) {
        std::this_thread::sleep_for(std::chrono::microseconds(master_period_us));
        send_packet(TIME_SYNC_MASTER, Ethernet::BROADCAST, message_counter);
        message_counter++;
        if (message_counter >= message_end) break;
    }
}

void PTP::slave_sync() {
    long long check_time_us = Traits<PTP>::SYNC_CHECK_INTERVAL_US;
    long long max_no_sync_time_us = Traits<PTP>::MAX_NO_SYNC_TIME_US;

    last_msg_timestamp = now_us();

    while (true){
        std::this_thread::sleep_for(std::chrono::microseconds(check_time_us));
        long long now = now_us();

        if (last_msg_timestamp + max_no_sync_time_us <= now){
            std::cout << "[SPTP Escravo] Enviando sync request broadcast." << std::endl;
            send_packet(TIME_SYNC_REQUEST, _current_master_mac, 0);
        }
    }
}

bool PTP::process(MessagePacket* packet) {
    if (!packet) return false;

    last_msg_timestamp = now_us();

    // it is for me, process it
    if (this->is_master == true){
        delay_resp(packet);
        return 1;
    }
    else {
        delay_req(packet);
        return 1;
    }

    _raw_socket_nic->free(packet);
    return true;
}

void PTP::delay_req(MessagePacket* packet) {

    // send the delay request
    if (packet->data_type == TIME_SYNC_MASTER) {
        timestamp now = now_us();

        // t1
        _sync_data.update_value(packet->data.i, MASTER_SYNC, packet->timestamp);

        // t2
        _sync_data.update_value(packet->data.i, SLAVE_SYNC, now);

        // t3
        _sync_data.update_value(packet->data.i, DELAY_REQ, now);

        send_packet(TIME_SYNC_DELAY_REQ, _current_master_mac, packet->data.i);
    }

    // update the clock
    else if (packet->data_type == TIME_SYNC_DELAY_RESP){

        // t4
        _sync_data.update_value(packet->data.i, DELAY_RESP, packet->timestamp);

        update_clock();
    }


}

void PTP::delay_resp(MessagePacket* packet) {
    if (packet->data_type == TIME_SYNC_DELAY_REQ){
        last_msg_timestamp = 0;
        Ethernet::Address receiver;
        receiver.init(packet->sender_mac);
        send_packet(TIME_SYNC_DELAY_RESP, receiver, packet->data.i);
    }

    else if (packet->data_type == TIME_SYNC_REQUEST){
        static int sync_request_val = 50;
        std::cout << "[SPTP Mestre] Recebido sync request. Enviando sync broadcast." << std::endl;
        send_packet(TIME_SYNC_MASTER, Ethernet::BROADCAST, sync_request_val);
        sync_request_val++;
    }
}


/**
 * @brief [NOVA FUNÇÃO] Define um novo mestre PTP.
 * Chamado pelo GMP ao trocar de grupo.
 */
void PTP::setMaster(const Ethernet::Address& new_master_mac) {
    // Se o MAC for nulo, paramos a sincronização
    if (new_master_mac == Ethernet::Address()) {
        std::cout << "[SPTP Escravo] Mestre PTP removido (aguardando novo grupo)." << std::endl;
    } else {
        std::cout << "[SPTP Escravo] Novo mestre PTP definido: " << new_master_mac.to_string() << std::endl;
    }
    _current_master_mac = new_master_mac;
    // Limpa o histórico de amostras para forçar uma nova sincronização
    std::memset(_sync_data.samples.data(), 0, sizeof(SyncSample) * _sync_data.samples.size());
}


void PTP::update_clock() {
    static int counter = 0;
    const int abrupt_interval = 5;

    int idx = _sync_data.current_index;
    const SyncSample& s = _sync_data.samples[idx];

    timestamp t1 = s.master_sync;
    timestamp t2 = s.slave_sync;
    timestamp t3 = s.delay_req;
    timestamp t4 = s.delay_resp;

    if (!t1 || !t2 || !t3 || !t4) {
        std::cerr << "[SPTP Escravo] Amostra incompleta (faltam timestamps)." << std::endl;
        return;
    }

    long long offset_us = ((t2 - t1) - (t4 - t3)) / 2;
    long long delay_us  = ((t2 - t1) + (t4 - t3)) / 2;

    const long long MAX_REASONABLE_DELAY_US = 50000;

    if (delay_us < 0 || delay_us > MAX_REASONABLE_DELAY_US) {
        std::cerr << "[SPTP Escravo] Amostra " << idx
                  << " descartada. Delay irreal: " << delay_us << " us" << std::endl;
        // Limpa apenas esta amostra para não ser re-processada
        _sync_data.samples[idx] = {};
        return; // Não usa esta amostra
    }

    std::cout << "[SPTP Escravo] Offset = " << offset_us
              << " us | Delay = " << delay_us << " us" << std::endl;

    counter++;

    if (counter >= abrupt_interval) {
        // Hard jump
        struct timeval tv{};
        long long corrected_us = t2 - offset_us;
        tv.tv_sec  = corrected_us / 1'000'000;
        tv.tv_usec = corrected_us % 1'000'000;
        if (tv.tv_usec < 0) {
            tv.tv_sec  -= 1;
            tv.tv_usec += 1'000'000;
        }

        if (settimeofday(&tv, nullptr) == 0) {
            std::cout << "[SPTP Escravo] Relógio ajustado abruptamente ("
                      << offset_us << " us)" << std::endl;
            // Apaga as amostras guardadas antes do ajuste de relogio
            std::memset(_sync_data.samples.data(), 0, sizeof(SyncSample) * _sync_data.samples.size());
        } else {
            perror("[SPTP Escravo] Erro ao ajustar relógio abruptamente");
        }

        counter = 0;
    }
}





// Implementation of the send method with routing logic
int PTP::send(Address& from, Address& to, const void* data, unsigned int size) {
    return -1;
}

// Extracting data from received buffer
int PTP::receive(MessagePacket* buf, Address& from, void* data, unsigned int size) {
    return -1;
}



void PTP::free(MessagePacket* buf, Address addr) {
    (void)addr; // Address is no longer needed to decide
    if (buf && _raw_socket_nic) {
        _raw_socket_nic->free(buf);
    }
}