#include "api/raw_socket_engine.hpp"
#include "api/nic.hpp"
#include "api/rt_csvp.hpp"
#include "api/communicator.hpp"
#include "gateway.hpp"
#include "api/shared_memory_engine.hpp"

#include <iostream>

int main() {

    try {
        // 1. Inicializa as camadas singleton da pilha de rede
        RawSocketEngine raw_engine;
        SharedMemoryEngine shm_engine;

        NIC nic_external(&raw_engine);
        NIC nic_internal(&shm_engine);
        RT_CSVP channel(&nic_internal, &nic_external);

        // 2. Define o endereço e cria o Communicator para este componente
        const RT_CSVP::Port ECU_PORT = 1001;
        RT_CSVP::Address my_address(NIC::Address(), ECU_PORT);
        Communicator<RT_CSVP> comm(&channel, my_address);

        Gateway gateway(0, &comm);
        std::cout << "[Main] Processo do gateway inicializado com sucesso." << std::endl;
        gateway.start();

    } catch (const std::exception& e) {
        std::cerr << "[Main] Um erro crítico ocorreu: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
