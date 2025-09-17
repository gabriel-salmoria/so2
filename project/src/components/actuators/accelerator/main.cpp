#include "Accelerator.hpp"
#include "api/nic.hpp"
#include "api/shared_memory_engine.hpp"
#include "api/rt_csvp.hpp"

#include "helpers/packets.hpp"

#include <future>

int main() {
    try {

        SharedMemoryEngine engine;
        engine.subscribe(ACCELERATION_INFO);

        NIC nic(&engine);
        RT_CSVP channel(&nic);

        const RT_CSVP::Port ACTUATOR_LOGICAL_PORT = 3001;
        RT_CSVP::Address actuator_address(NIC::Address(), ACTUATOR_LOGICAL_PORT);
        Communicator<RT_CSVP> comm(&channel, actuator_address);

        Accelerator accelerator(201, &comm);
        accelerator.start();

        std::promise<void>().get_future().wait();

    } catch (const std::exception& e) {
        std::cerr << "Erro no processo Accelerator: " << e.what() << std::endl;
    }
    return 0;
}
