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


// This constructor is only attached to the raw socket NIC.
PTP::PTP(NIC* raw_socket_nic)
    : Protocol<NIC, PTP>(raw_socket_nic, Traits<PTP>::ETHERNET_PROTOCOL_NUMBER),
      _raw_socket_nic(raw_socket_nic),
      _sync_data(),
      last_msg_timestamp(0),
      have_synced(false)
{

    if (!_raw_socket_nic) {
        throw std::invalid_argument("SPTP: The raw_socket_nic cannot be null.");
    }


    my_mac = _raw_socket_nic->address();
    _raw_socket_nic->attach(this, Ethernet::PTP);

    if (my_mac == MASTER_MAC) {
        std::cout << "[SPTP] Iniciando em modo MESTRE." << std::endl;
        this->is_master = true;
        periodic_sync_thread = std::thread(&PTP::master_sync, this);

    }

    else {
        std::cout << "[SPTP] Iniciando em modo ESCRAVO. Sincronizando com " << MASTER_MAC.to_string() << std::endl;
        this->is_master = false;
        periodic_sync_thread = std::thread(&PTP::slave_sync, this);
    }

    periodic_sync_thread.detach();
}

PTP::~PTP() {

    if (periodic_sync_thread.joinable()) {
         periodic_sync_thread.detach();
    }
}

bool PTP::send_packet(DataType type, Ethernet::Address addr, int id){
    unsigned int payload_size = sizeof(MessagePacket);

    Buffer buf = _raw_socket_nic->alloc(
        addr,
        Ethernet::PTP,
        payload_size
    );

    if (!buf) {
        std::cerr << "[PTP] Falha ao alocar buffer." << std::endl;
        return 0;
    }

    void* payload_ptr = buf->get_payload_ptr();
    if (!payload_ptr) {
        std::cerr << "[PTP] ERRO: Payload Ptr é nulo!" << std::endl;
        _raw_socket_nic->free(buf);
        return 0;
    }

    MessagePacket* sync_packet = static_cast<MessagePacket*>(payload_ptr);

    // 3. Preenche a struct
    long long t1_sender_timestamp_cA = now_us();
    sync_packet->timestamp = t1_sender_timestamp_cA;
    sync_packet->data_type = type;
    sync_packet->data.i = id;

    memcpy(sync_packet->sender_mac, my_mac.bytes, 6);
    memcpy(sync_packet->receiver_mac, addr.bytes, 6);



    buf->set_payload_size(payload_size);

    int bytes_sent = _raw_socket_nic->send(buf);

    if (bytes_sent <= 0) {
        std::cerr << "[PTP] Falha ao ENVIAR buffer." << std::endl;
    }

    _raw_socket_nic->free(buf);

    return 1;
}


void PTP::master_sync() {
    std::cout << "[SPTP Mestre] Thread 'MasterSync' iniciada." << std::endl;

    long long master_period_us = 500'000;
    int message_counter = 1;
    int message_end = 30;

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
            send_packet(TIME_SYNC_REQUEST, MASTER_MAC, 0);
        }
    }
}

bool PTP::process(Buffer buf) {
    if (!buf) return false;

    void* payload_ptr = buf->get_payload_ptr();
    if (!payload_ptr) {
        std::cerr << "[PTP] ERRO: Payload Ptr é nulo!" << std::endl;
        _raw_socket_nic->free(buf);
        return true;
    }

    MessagePacket* packet = static_cast<MessagePacket*>(payload_ptr);

    // if not for me, discard.
    Ethernet::Address receiver;
    receiver.init(packet->receiver_mac);
    if (receiver != my_mac and receiver != Ethernet::BROADCAST){
        _raw_socket_nic->free(buf);
        return false;
    }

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

    _raw_socket_nic->free(buf);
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

        send_packet(TIME_SYNC_DELAY_REQ, MASTER_MAC, packet->data.i);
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




void PTP::update_clock() {
    static int counter = 0;
    const int abrupt_interval = 10;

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
            tv.tv_usec += 1'000'000;
            tv.tv_sec  -= 1;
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
int PTP::receive(Buffer buf, Address& from, void* data, unsigned int size) {
    return -1;
}



void PTP::free(Buffer buf, Address addr) {
    (void)addr; // Address is no longer needed to decide
    if (buf && _raw_socket_nic) {
        _raw_socket_nic->free(buf);
    }
}
