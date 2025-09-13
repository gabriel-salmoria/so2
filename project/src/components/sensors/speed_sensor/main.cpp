#include "SpeedSensor.hpp"
#include "api/nic.hpp"
#include "api/shared_memory_engine.hpp"
#include "api/rt_csvp.hpp"
#include <future>

int main() {
    try {
        SharedMemoryEngine engine;
        NIC nic(&engine);
        RT_CSVP channel(&nic);

        const RT_CSVP::Port SENSOR_PORT = 2001;
        RT_CSVP::Address sensor_address(NIC::Address(), SENSOR_PORT);
        Communicator<RT_CSVP> comm(&channel, sensor_address);

        SpeedSensor speed_sensor(101, &comm);

        //Port port = speed_sensor.shm_layout->sendRegistration();

        //speed_sensor._port = port;
        //engine._port = port;

        speed_sensor.start();

        // Mantém o processo principal vivo
        std::promise<void>().get_future().wait();

    } catch (const std::exception& e) {
        std::cerr << "Erro no processo SpeedSensor: " << e.what() << std::endl;
    }
    return 0;
}
