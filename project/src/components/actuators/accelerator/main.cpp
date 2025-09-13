#include "Accelerator.hpp"
#include "api/nic.hpp"
#include "api/shared_memory_engine.hpp"
#include "api/rt_csvp.hpp"
#include <future>

int main() {
    try {

        // 1. engine é criada e automaticamente regista-se, obtendo uma porta física.

        SharedMemoryEngine engine;
        NIC nic(&engine);
        RT_CSVP channel(&nic);

        // 2. Define o endereço LÓGICO para o Communicator.
        // Esta porta (3001) é para o protocolo RT_CSVP e não tem relação direta
        // com a porta física da memória partilhada, que é um detalhe da Engine.
        const RT_CSVP::Port ACTUATOR_LOGICAL_PORT = 3001;
        RT_CSVP::Address actuator_address(NIC::Address(), ACTUATOR_LOGICAL_PORT);
        Communicator<RT_CSVP> comm(&channel, actuator_address);

        // 3. componente é criado e iniciado
        Accelerator accelerator(201, &comm);
        //Port port = accelerator.shm_layout->sendRegistration();
        std::cout << "Porta recebida pelo Accelerator: " << (int)engine.getPort() << std::endl;

        //accelerator._port = port;
        //engine._port = port;

        accelerator.start();
        // 4. mantém o processo principal vivo
        std::promise<void>().get_future().wait();

    } catch (const std::exception& e) {
        std::cerr << "Erro no processo Accelerator: " << e.what() << std::endl;
    }
    return 0;
}
