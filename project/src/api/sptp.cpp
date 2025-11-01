#include "api/sptp.hpp"
#include "helpers/traits.hpp"

#include <arpa/inet.h> 
#include <chrono>
#include <cstring>     
#include <iostream>
#include <cmath>       
#include <limits>      
#include <ratio>
#include <thread>
#include <sys/timex.h>  // Para adjtimex()
#include <stdio.h>      // Para perror()
#include <cmath>        // Para std::abs() e llround()
#include <limits>       // Para std::numeric_limits<>
#include <cstring>      // Para std::memset()

// [TEMP] Remember to send sync requests to peers if network is silent for too long! THIS LOGIC IS NOT YET IMPLEMENTED!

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
    
    // Inicia a thread que verifica timeouts de sincronia
    periodic_sync_thread = std::thread([this]() { this->periodic_sync(); });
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

// Implementation of the send method with routing logic
int SPTP::send(Address& from, Address& to, const void* data, unsigned int size) {

    // 1. Allocate a buffer from the chosen NIC. The NIC's alloc will handle headers.
    unsigned int packet_size = sizeof(Header) + size;
    Buffer buf = _raw_socket_nic->alloc(to.paddr(), Traits<RT_CSVP>::ETHERNET_PROTOCOL_NUMBER, packet_size);
    if (!buf) {
        return -1; // Allocation failed
    }

    // 2. Get a pointer to the Ethernet frame's payload area.
    void* payload_ptr = buf->get_payload_ptr();
    if (!payload_ptr) {
        _raw_socket_nic->free(buf);
        return -1;
    }

    // 3. Construct our protocol header (SPTP) in that payload area.
    Header* proto_header = static_cast<Header*>(payload_ptr);
    proto_header->source_port = htons(from.port());
    proto_header->dest_port = htons(to.port());

    // 4. Copy the application data (the final payload) to the space right after our header.
    void* data_ptr = reinterpret_cast<void*>(proto_header + 1);
    memcpy(data_ptr, data, size);

    buf->set_payload_size(sizeof(Header) + size);

    // 5. Send the complete buffer using the chosen NIC.
    return _raw_socket_nic->send(buf);
}

// Extracting data from received buffer
int SPTP::receive(Buffer buf, Address& from, void* data, unsigned int size) {
    std::cout << "[SPTP] Receive CALLED" << std::endl;
    if (!buf) {
        return -1;
    }

    // 1. Get the payload from the buffer via the interface.
    void* payload_ptr = buf->get_payload_ptr();
    if (!payload_ptr) {
        return -1;
    }

    // 2. Get our protocol's header.
    Header* proto_header = static_cast<Header*>(payload_ptr);

    // 3. Construct the full source address (MAC from the link layer + Port from our layer).
    from = Address(buf->get_source_mac(), ntohs(proto_header->source_port));
    MessagePacket* msg = reinterpret_cast<MessagePacket*>(proto_header + 1);

    Ethernet::Address addr;
    for (int i = 0; i < 6; i++) {
        addr.bytes[i] = reinterpret_cast<uint8_t>(msg->sender_mac[i]);
    }

    from = Address(addr, ntohs(proto_header->source_port));

    // 4. Calculate the size of the application payload.
    unsigned int total_header_size = sizeof(Header);
    int app_payload_size = buf->get_payload_size() - total_header_size;
    if (app_payload_size < 0) {
        app_payload_size = 0;
    }

    // 5. Copy the application data to the user's buffer.
    unsigned int copy_size = (static_cast<unsigned int>(app_payload_size) > size) ? size : app_payload_size;
    if (copy_size > 0) {
        void* data_ptr = reinterpret_cast<void*>(proto_header + 1);
        memcpy(data, data_ptr, copy_size);
    }

    return copy_size;
}



void SPTP::free(Buffer buf, Address addr) {
    (void)addr; // Address is no longer needed to decide
    if (buf && _raw_socket_nic) {
        _raw_socket_nic->free(buf);
    }
}

bool SPTP::process_internally(Buffer buf) {
    // Salva o tempo de recebimento o mais rápido possível
    long long t2_receiver_timestamp_cB = now_us(); // This is c_B(t')

    if (!buf) {
        return false;
    }

    // Lê os dados do pacote
    long long t1_sender_timestamp_cA = buf->get_timestamp(); // This is c_A(t)
    Ethernet::Address src_mac = buf->get_source_mac();

    // --- LÓGICA DE MESTRE-ESCRAVO ---
    // SÓ processamos pacotes vindos do Mestre.
    // Ignoramos todos os outros (ex: de outros escravos).
    if (src_mac != MASTER_MAC) {
        std::cout << "[SPTP] Ignorando pacote de " << src_mac.to_string() 
                  << ". Não é o Mestre." << std::endl;
        _raw_socket_nic->free(buf); // Libera o buffer
        return true; // Pacote "manuseado" (ignorado)
    }

    // Se chegamos aqui, o pacote é do Mestre.
    // Atualiza o timestamp da última mensagem recebida.
    last_msg_timestamp = t2_receiver_timestamp_cB;

    // Calcula o offset (valor da amostra)
    long long new_sample_value = t1_sender_timestamp_cA - t2_receiver_timestamp_cB;

    // Pega os dados do *único* mestre que rastreamos
    SyncData& data = _sync_data;

    // Insere a nova amostra no registrador circular
    data.samples[data.current_index].sample_value = new_sample_value;
    data.samples[data.current_index].sender_time_cA = t1_sender_timestamp_cA;
    data.current_index = (data.current_index + 1) % Traits<SPTP>::SHIFT_REGISTER_SIZE;

    if (data.sample_count < Traits<SPTP>::SHIFT_REGISTER_SIZE) {
        data.sample_count++;
    }

    // Libera o buffer (movido da v2)
    _raw_socket_nic->free(buf);

    // Chama o sync_clock (sem MAC, pois só há 1)
    sync_clock(); 

    return true; // Pacote manuseado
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
            have_synced = true; 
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

/**
 * @brief Thread de timeout (baseada na sua "correção" da v2, que está correta)
 */
void SPTP::periodic_sync() {
    long long check_time_us = Traits<SPTP>::SYNC_CHECK_INTERVAL_US;
    long long max_no_sync_time_us = Traits<SPTP>::MAX_NO_SYNC_TIME_US;

    MessagePacket packet;
    std::memset(&packet, 0, sizeof(packet)); // Zera o pacote
    packet.data_type = TIME_SYNC_REQUEST;
    unsigned int packet_size = sizeof(MessagePacket);

    while (true){
        std::this_thread::sleep_for(std::chrono::microseconds(check_time_us));
        long long now = now_us();

        // Esta é a sua lógica correta de timeout da v2
        if (last_msg_timestamp + max_no_sync_time_us <= now){
            
            // Se já estávamos sincronizados, perdemos a sincronia.
            if (have_synced){
                std::cout << "[SPTP] Timeout: perdemos a sincronização com o Mestre. Requisitando..." << std::endl;
                have_synced = false; // Desativa o adjtimex
                _sync_data = SyncData(); // Reseta os dados do filtro
            }

            // Envia um broadcast pedindo sync (v1)
            Buffer buf = _raw_socket_nic->alloc(Ethernet::BROADCAST, 
                                                Traits<SPTP>::ETHERNET_PROTOCOL_NUMBER, 
                                                packet_size);
            
            // (Lógica da v2 para popular o buffer)
            void* payload = buf->get_payload_ptr();
            memcpy(payload, &packet, packet_size);
            buf->set_payload_size(packet_size);

            _raw_socket_nic->send(buf);
            _raw_socket_nic->free(buf);
        }
    }
}
