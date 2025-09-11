#include "api/raw_socket_engine.hpp"
#include "ecu.hpp"
#include "api/nic.hpp"
#include "api/rt_csvp.hpp"
#include "api/communicator.hpp"

int main() {
    std::cout << "[Main] Lançador do processo da ECU..." << std::endl;

    try {
        // 1. Inicializa as camadas singleton da pilha de rede
        RawSocketEngine engine;
        NIC nic(&engine);
        RT_CSVP channel(&nic);

        // 2. Define o endereço e cria o Communicator para este componente
        const RT_CSVP::Port ECU_PORT = 1001;
        RT_CSVP::Address my_address(nic.address(), ECU_PORT);
        Communicator<RT_CSVP> comm(&channel, my_address);

        // 3. Cria a instância do componente, injetando sua dependência (o communicator)
        ECU ecu(1, &comm); // ID do componente = 1

        // 4. Inicia o ciclo de vida do componente. O start() chamará o initialize(),
        //    que por sua vez lançará as threads internas.
        ecu.start();

        // 5. O processo principal agora espera o componente terminar (neste caso, nunca)
        ecu.process();

    } catch (const std::exception& e) {
        std::cerr << "[Main] Um erro crítico ocorreu: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
