#include "api/sptp.hpp"
#include "helpers/traits.hpp"

#include <arpa/inet.h>
#include <chrono>
#include <cstring>
#include <iostream>
#include <cmath>
#include <limits>
#include <thread>
#include <sys/timex.h>  // Para adjtimex()
#include <stdio.h>      // Para perror()
#include <cmath>        // Para std::abs() e llround()
#include <limits>       // Para std::numeric_limits<>
#include <cstring>      // Para std::memset()
#include <iostream>


#include "helpers/packets.hpp"


// This constructor is only attached to the raw socket NIC.
SPTP::SPTP(NIC* raw_socket_nic)
    : Protocol<NIC, SPTP>(raw_socket_nic, Traits<SPTP>::ETHERNET_PROTOCOL_NUMBER),
      _raw_socket_nic(raw_socket_nic),
      _sync_data(), // Inicializa a struct de dados do mestre
      last_msg_timestamp(0),
      have_synced(false) // Começamos sem sincronia
{
    if (!_raw_socket_nic) {
        throw std::invalid_argument("SPTP: The raw_socket_nic cannot be null.");
    }
    Ethernet::Address my_mac = _raw_socket_nic->address();


    _raw_socket_nic->attach(this, Ethernet::SPTP);

    if (my_mac == MASTER_MAC) {
        // Esta VM é o MESTRE
        std::cout << "[SPTP] Iniciando em modo MESTRE." << std::endl;
        periodic_sync_thread = std::thread(&SPTP::periodic_sync_master, this);

    } else {
        // Esta VM é um ESCRAVO
        std::cout << "[SPTP] Iniciando em modo ESCRAVO. Sincronizando com " << MASTER_MAC.to_string() << std::endl;
        periodic_sync_thread = std::thread(&SPTP::periodic_sync_slave, this);
    }

    periodic_sync_thread.detach();
}

SPTP::~SPTP() {
    // [TODO: Você deve implementar uma finalização limpa da thread]
    // Por exemplo, usando um std::atomic<bool> _running = false;
    // e então chamando periodic_sync_thread.join();

    if (periodic_sync_thread.joinable()) {
         periodic_sync_thread.detach();
    }
}


void SPTP::periodic_sync_master() {
    std::cout << "[SPTP Mestre] Thread 'periodic_sync_master' iniciada." << std::endl;

    long long master_period_us = 100'000;
    unsigned int payload_size = sizeof(MessagePacket);
    Ethernet::Address my_mac = _raw_socket_nic->address();

    while (true) {
        std::this_thread::sleep_for(std::chrono::microseconds(master_period_us));

        Buffer buf = _raw_socket_nic->alloc(
            Ethernet::BROADCAST,
            Ethernet::SPTP,
            payload_size
        );

        if (!buf) {
            std::cerr << "[SPTP Mestre] Falha ao alocar buffer." << std::endl;
            continue;
        }

        void* payload_ptr = buf->get_payload_ptr();
        if (!payload_ptr) {
            std::cerr << "[SPTP Mestre] ERRO: Payload Ptr é nulo!" << std::endl;
            _raw_socket_nic->free(buf);
            continue;
        }

        MessagePacket* sync_packet = static_cast<MessagePacket*>(payload_ptr);

        // 3. Preenche a struct
        long long t1_sender_timestamp_cA = now_us();
        sync_packet->timestamp = t1_sender_timestamp_cA;
        sync_packet->data_type = TIME_SYNC_MASTER;

        memcpy(sync_packet->sender_mac, my_mac.bytes, 6);


        std::cout << "[SPTP Mestre DEBUG] Timestamp: " << t1_sender_timestamp_cA << std::endl;

        buf->set_payload_size(payload_size);

        int bytes_sent = _raw_socket_nic->send(buf);

        if (bytes_sent <= 0) {
            std::cerr << "[SPTP Mestre] Falha ao ENVIAR buffer." << std::endl;
        }
        _raw_socket_nic->free(buf);

    }
}

void SPTP::periodic_sync_slave() {
    long long check_time_us = Traits<SPTP>::SYNC_CHECK_INTERVAL_US;
    long long max_no_sync_time_us = Traits<SPTP>::MAX_NO_SYNC_TIME_US;

    MessagePacket packet;
    std::memset(&packet, 0, sizeof(packet)); // Zera o pacote
    packet.data_type = TIME_SYNC_REQUEST;
    unsigned int packet_size = sizeof(MessagePacket);

    // Dispara um request na inicialização
    last_msg_timestamp = 0;

    while (true){
        std::this_thread::sleep_for(std::chrono::microseconds(check_time_us));
        long long now = now_us();

        // Lógica de timeout correta
        if (last_msg_timestamp + max_no_sync_time_us <= now){

            if (have_synced){
                std::cout << "[SPTP Escravo] Timeout: perdemos a sincronização com o Mestre." << std::endl;
                have_synced = false; // Desativa o adjtimex
                _sync_data = SyncData(); // Reseta o filtro
            }

            // Envia um broadcast pedindo sync
            std::cout << "[SPTP Escravo] Enviando sync request broadcast." << std::endl;
            Buffer buf = _raw_socket_nic->alloc(Ethernet::BROADCAST,
                                                Traits<SPTP>::ETHERNET_PROTOCOL_NUMBER,
                                                packet_size);

            if(buf) {
                // // --- LOG DE VERIFICAÇÃO ADICIONADO ---
                // unsigned short actual_proto_in_buffer = buf->get_ether_type();
                // std::cout << "[SPTP Escravo] Buffer alocado. Pedido: 0x"
                //           << std::hex << Traits<SPTP>::ETHERNET_PROTOCOL_NUMBER
                //           << ", No Buffer: 0x" << actual_proto_in_buffer << std::dec << std::endl;
                void* payload = buf->get_payload_ptr();
                memcpy(payload, &packet, packet_size);
                buf->set_payload_size(packet_size);
                _raw_socket_nic->send(buf);
                _raw_socket_nic->free(buf);
            } else {
                std::cerr << "[SPTP Escravo] Falha ao alocar buffer para sync request." << std::endl;
            }
        }
    }
}

bool SPTP::process_internally(Buffer buf) {
    long long t2_receiver_timestamp_cB = now_us();

    if (!buf) return false;

    void* payload_ptr = buf->get_payload_ptr();
    if (!payload_ptr) {
        std::cerr << "[SPTP Escravo] ERRO: Payload Ptr é nulo!" << std::endl;
            _raw_socket_nic->free(buf);
        return true;
    }

    MessagePacket* packet = static_cast<MessagePacket*>(payload_ptr);
    if (packet->data_type != TIME_SYNC_MASTER) {
        _raw_socket_nic->free(buf);
        return true;
    }


    // --- TESTE DE LEITURA DEFINITIVO ---
    std::cout << "-----------------------------------------------------" << std::endl;

    // Teste 2: Lendo com seu método (static_cast)
    MessagePacket* sync_packet_cast = static_cast<MessagePacket*>(payload_ptr);
    long long t1_com_static_cast = sync_packet_cast->timestamp;
    std::cout << "[SPTP DEBUG] Valor lido com STATIC_CAST: " << t1_com_static_cast << std::endl;

    // Teste 3: Lendo com o método seguro (memcpy)
    MessagePacket sync_packet_local;
    memcpy(&sync_packet_local, payload_ptr, sizeof(MessagePacket));
    long long t1_com_memcpy = sync_packet_local.timestamp;
    std::cout << "[SPTP DEBUG] Valor lido com MEMCPY: " << t1_com_memcpy << std::endl;
    std::cout << "-----------------------------------------------------" << std::endl;

    // --- FIM DO TESTE ---

    // Vamos usar o valor do memcpy para o resto da lógica (ou o seu se preferir)
    long long t1_sender_timestamp_cA = t1_com_memcpy;
    // long long t1_sender_timestamp_cA = t1_com_static_cast; // <- O seu código original

    std::cout << "[SPTP] Pacote SYNC lido. t1(Mestre): " << t1_sender_timestamp_cA << std::endl;

    // Atualiza o timestamp de timeout
    last_msg_timestamp = t2_receiver_timestamp_cB;

    long long new_sample_value = t1_sender_timestamp_cA - t2_receiver_timestamp_cB;

    // Salva a amostra
    SyncData& data = _sync_data;
    data.samples[data.current_index].sample_value = new_sample_value;
    data.samples[data.current_index].sender_time_cA = t1_sender_timestamp_cA;
    data.current_index = (data.current_index + 1) % Traits<SPTP>::SHIFT_REGISTER_SIZE;
    if (data.sample_count < Traits<SPTP>::SHIFT_REGISTER_SIZE) data.sample_count++;

    _raw_socket_nic->free(buf);

    sync_clock();
    return true;
}

void SPTP::sync_clock() {
    // This function implements the drift calculation from your article's Equation (2):
    // Drift f_e = [term(t2) - term(t1)] / [c_A(t_2) - c_A(t_1)]
    // where term(t) = c_A(t) - c_B(t')

    const double MAX_REASONABLE_DRIFT_PPM = 500.0;
    const double ADJTIMEX_THRESHOLD_PPM = 0.01;
    const double ADJTIMEX_SCALE = 65536.0;
    const double FILTER_WEIGHT = 0.001;

    // --- Fim das Constantes ---

    const int reg_size = Traits<SPTP>::SHIFT_REGISTER_SIZE;

    // Carrega os dados do *Mestre* (membro da classe)
    SyncData& data = _sync_data;

    // Precisa de 2 amostras para calcular
    if (data.sample_count < 2) {
        std::cout << "[SPTP] Amostras insuficientes do Mestre para calcular drift: " << data.sample_count << std::endl;
        return;
    }

    // (Lógica da v2) Ativação da Sincronização
    if (!have_synced) {
        if (data.sample_count >= reg_size) {
            std::cout << "[SPTP] === Sincronização ATIVADA (" << data.sample_count << " amostras). Aplicando drift ao kernel. ===" << std::endl;
            std::cout << "[SPTP] valor do have_synced antes de mudar quando sincroniza " << have_synced << std::endl;
            have_synced = true;
            std::cout << "[SPTP] valor do have_synced depois de mudar quando sincroniza " << have_synced << std::endl;
        } else {
            // Agora este log não vai mais pular, pois 'data' é sempre a mesma
            std::cout << "[SPTP] Coletando amostras para estabilizar ("
                      << data.sample_count << "/" << reg_size << ")" << std::endl;
        }
    }

    // (Lógica da v2) Pega as duas últimas amostras
    int idx_t2 = (data.current_index - 1 + reg_size) % reg_size;
    int idx_t1 = (data.current_index - 2 + reg_size) % reg_size;
    SyncSample sample_t1 = data.samples[idx_t1];
    SyncSample sample_t2 = data.samples[idx_t2];

    // (Lógica da v2) Calcula o drift
    double numerator = sample_t2.sample_value - sample_t1.sample_value;
    double denominator = static_cast<double>(sample_t2.sender_time_cA - sample_t1.sender_time_cA);

// --- LOG DE DEBUG ADICIONADO ---
    std::cout << "[SPTP DEBUG] t2_timestamp_mestre: " << sample_t2.sender_time_cA
              << ", t1_timestamp_mestre: " << sample_t1.sender_time_cA
              << ", Denominador: " << denominator << std::endl;
    // --- FIM DO LOG ---

    if (std::abs(denominator) < 1.0) {
        std::cout << "[SPTP] Denominador de drift muito pequeno. Ignorando amostra." << std::endl;
        return;
    }

    double peer_drift_ratio = numerator / denominator;
    double peer_drift_ppm = peer_drift_ratio * 1'000'000.0;

    // (Lógica da v2) Proteção contra Outliers
    if (std::abs(peer_drift_ppm) > MAX_REASONABLE_DRIFT_PPM) {
        std::cout << "[SPTP] === Alerta: Drift extremo detectado (" << peer_drift_ppm
                  << " ppm). Ignorando amostra (outlier). ===" << std::endl;
        return; // Ignora esta amostra completamente
    } else {
        // --- PRINT ADICIONADO ---
        // Se a amostra NÃO é um outlier, ela foi aceita.
        std::cout << "[SPTP] Amostra válida aceita. Drift: " << peer_drift_ppm << " ppm." << std::endl;
        // --- FIM DO PRINT ---
    }

    // (Lógica da v2) "Aquecimento" (Priming) e Filtro IIR
    if (!data.is_filter_primed) {
        data.filtered_drift_ratio = peer_drift_ratio;
        data.is_filter_primed = true;
        std::cout << "[SPTP] Filtro aquecido com o primeiro drift: " << peer_drift_ppm << " ppm." << std::endl;
    } else {
        data.filtered_drift_ratio = (FILTER_WEIGHT * peer_drift_ratio) +
                                    ((1.0 - FILTER_WEIGHT) * data.filtered_drift_ratio);
    }

    double current_filtered_ppm = data.filtered_drift_ratio * 1'000'000.0;

    // (Lógica da v2) Bloco de Ajuste do Kernel (adjtimex)

    if (have_synced) {
        std::cout << "[SPTP] Bloco 'if (have_synced)' ACESSADO. Verificando dead-band..." << std::endl;
        double drift_diff_ppm = std::abs(current_filtered_ppm - data.last_applied_drift_ppm);

        // (Lógica da v2) Threshold (Dead-band)
        if (drift_diff_ppm < ADJTIMEX_THRESHOLD_PPM) {
            std::cout << "[SPTP] Drift estável (" << current_filtered_ppm
                      << " ppm). Mudança (" << drift_diff_ppm
                      << " ppm) abaixo do threshold. Sem ajuste." << std::endl;
            return;
        }

        std::cout << "[SPTP] === Ajuste de Clock (Mestre) ===" << std::endl;
        std::cout << "[SPTP] Mudança de drift: " << drift_diff_ppm << " ppm. Aplicando novo valor: "
                  << current_filtered_ppm << " ppm." << std::endl;

        // (Lógica da v2) Preparar e Chamar adjtimex
        double freq_scaled_double = current_filtered_ppm * ADJTIMEX_SCALE;
        long long freq_ll = llround(freq_scaled_double);
        const long long TX_FREQ_MIN = std::numeric_limits<long>::min();
        const long long TX_FREQ_MAX = std::numeric_limits<long>::max();

        if (freq_ll < TX_FREQ_MIN) freq_ll = TX_FREQ_MIN;
        if (freq_ll > TX_FREQ_MAX) freq_ll = TX_FREQ_MAX;

        struct timex tx;
        std::memset(&tx, 0, sizeof(tx));
        tx.modes = ADJ_FREQUENCY;
        tx.freq = static_cast<long>(freq_ll);

        int rc = adjtimex(&tx);
        if (rc < 0) {
            perror("[SPTP] Erro ao chamar adjtimex");
        } else {
            data.last_applied_drift_ppm = current_filtered_ppm;
            std::cout << "[SPTP] Ajuste aplicado. tx.freq(scaled)=" << tx.freq
                      << ". adjtimex retornou estado=" << rc << std::endl;
        }
    }
}


// Implementation of the send method with routing logic
int SPTP::send(Address& from, Address& to, const void* data, unsigned int size) {
    return -1;
}

// Extracting data from received buffer
int SPTP::receive(Buffer buf, Address& from, void* data, unsigned int size) {
    return -1;
}



void SPTP::free(Buffer buf, Address addr) {
    (void)addr; // Address is no longer needed to decide
    if (buf && _raw_socket_nic) {
        _raw_socket_nic->free(buf);
    }
}
