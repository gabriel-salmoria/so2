#include "api/nic.hpp"
#include <iostream>
#include <cstring>

// Pacote de dados específico para este sensor
struct AccelerationDataPacket {

    int sensor_id;
    float Acceleration_ms2;
} __attribute__((packed));

// --- Construtor e Destrutor ---

NIC::NIC(Engine* engine)
    // A lista de inicialização de membros
    // Inicializa os membros da classe antes do corpo do construtor ser executado.
    :
      _receive_thread(),
      _running(true),
      _engine(engine)
{

    if (!engine) {
        throw std::invalid_argument("Engine cannot be null");
    }

    // Inicia a thread interna de recebimento que rodará em background.
    _receive_thread = std::thread(&NIC::receive_thread_loop, this);
}

NIC::~NIC() {
    _running = false; // Sinaliza para a thread terminar
    if (_receive_thread.joinable()) {
        // Em um cenário real, seria necessário um mecanismo para desbloquear a chamada
        // do receive() da engine (ex: fechar o socket) para garantir que a thread termine.
        _receive_thread.join();
    }
}

void NIC::receive_thread_loop() {
    std::cout << "NIC: Thread de recebimento iniciada." << std::endl;
    while (_running) {
        // 1. Pega um buffer para o recebimento (buffer pode ser de qualquer tipo)
        Buffer buf = _engine->alloc(Address(), 0, 1500);
        // Caso não tenha buffer vazio, ela espera e tenta de novo
        if (!buf) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10)); // Pool vazio, aguarda um pouco
            continue;
        }

        // 2. Bloqueia e espera por um pacote da engine.
        int bytes_read = _engine->receive(buf);
        std::cout << "NIC: Pacote recebido com " << bytes_read << " bytes." << std::endl;

        if (bytes_read > 0) {
            // 4. Inspeciona o frame para descobrir o número do protocolo
            //protocol_number proto = buf->get_ether_type();
            Protocol_Number proto = Ethernet::RT_CSVP;

            // 5. O PASSO CHAVE: Notifica todos os observers (Protocolos) inscritos para este protocolo.
            // Isso chama o método update() da camada de Protocolo.
            bool delivered = Observed::notify(proto, buf);

            // Se nenhum observer estava escutando, nós devemos liberar o buffer.
            if (!delivered) {
                _engine->free(buf);
            }
        } else {
            // Se o receive falhou ou deu timeout, apenas devolve o buffer para o pool.
            _engine->free(buf);
        }
    }
    std::cout << "NIC: Thread de recebimento finalizada." << std::endl;
}

// --- Métodos de Envio ---

// METODO NAO IMPLEMENTADO
int NIC::send(Address dest, Protocol_Number prot, const void* data, unsigned int size) {
    /*
    // Pega um buffer vazio, já informando o destino e o protocolo
    Buffer buf = this->alloc(dest, prot, size);
        if (!buf) {
        std::cerr << "NIC Error: Falha ao alocar buffer para envio." << std::endl;
        return -1;
    }
    memcpy(buf->get_payload_ptr(), data, size);
    buf->set_payload_size(size);

    return this->send(buf);
    */  return -1; // Placeholder
    }


// Envio efetivo de pacote ethernet com buffer (Interface de Alta Performance)
int NIC::send(Buffer buf) {
    if (!buf) return -1;

    // A Engine sabe como extrair os dados necessários do AbstractBuffer para enviar.
    int bytes_sent = _engine->send(buf);

    // get base pointer as bytes
    auto base = reinterpret_cast<std::uint8_t*>(buf->get_payload_ptr());
    auto ptr = base + sizeof(Header);
    auto packet = reinterpret_cast<const AccelerationDataPacket*>(ptr);
    std::cout << "[Accel] sensor_id=" << packet->sensor_id << " accel=" << packet->Acceleration_ms2 << " m/s^2" << std::endl;
    return bytes_sent;
}


// --- Métodos de Gerenciamento de Buffer ---

NIC::Buffer NIC::alloc(Address dst, Protocol_Number prot, unsigned int payload_size) {
   return _engine->alloc(dst, prot, payload_size);
}

// Recebe um buffer livre e adicione de volta a fila
void NIC::free(Buffer buf) {
    _engine->free(buf);
}
