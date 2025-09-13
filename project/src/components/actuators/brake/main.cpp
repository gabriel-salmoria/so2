#include "Brake.hpp"
#include "api/nic.hpp"
#include "api/shared_memory_engine.hpp"
#include "api/rt_csvp.hpp"
#include <future>

int main() {
    try {
        SharedMemoryEngine engine;
        NIC nic(&engine);

        RT_CSVP channel(&nic);

        const RT_CSVP::Port ACTUATOR_PORT = 3002;
        RT_CSVP::Address actuator_address(NIC::Address(), ACTUATOR_PORT);
        Communicator<RT_CSVP> comm(&channel, actuator_address);

        Brake Brake(201, &comm);
        //Port port = Brake.shm_layout->sendRegistration();
        std::cout << "Porta recebida pelo Brake: " << (int)engine.getPort() << std::endl;

        //Brake._port = port;
        //engine._port = port;

        Brake.start();

        std::promise<void>().get_future().wait();

    } catch (const std::exception& e) {
        std::cerr << "Erro no processo Brake: " << e.what() << std::endl;
    }
    return 0;
}
