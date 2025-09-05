#pragma once

#include "../../../../include/components/gateway.hpp"
#include "api/rt_csvp.hpp"   // Precisamos do tipo RT_CSVP para o template

// Estrutura do pacote de dados que a nossa aplicação ECU irá trocar.
struct AppPacket {
    Ethernet::Address sender_mac;
    uint8_t new_flag;
    int value;
} __attribute__((packed));

// A classe ECU é a implementação concreta da nossa hierarquia de componentes.
class ECU : public Gateway<RT_CSVP> {
public:
    // O construtor recebe o ID e o Communicator, e os repassa para a classe base.
    ECU(int id, Communicator<RT_CSVP>* comm);
    ~ECU();

    // --- Implementação do "Contrato" da Classe Component ---
    void initialize() override;
    void process() override;
    void shutdown() override;
    void handleMessage(const Message& msg) override;

private:
    // Métodos privados para a lógica das threads
    void sender_loop();
    void receiver_loop();

    // Membros para controle das threads
    std::thread _sender_thread;
    std::thread _receiver_thread;
    bool _running;
};