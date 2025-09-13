#include "AccelerationSensor.hpp"
#include "api/nic.hpp"
#include "api/shared_memory_engine.hpp"
#include "api/rt_csvp.hpp"
#include <future>

int main() {
    try {
        SharedMemoryEngine engine;
        NIC nic(&engine);
        RT_CSVP channel(&nic);

        const RT_CSVP::Port SENSOR_PORT = 2002;
        RT_CSVP::Address sensor_address(NIC::Address(), SENSOR_PORT);
        Communicator<RT_CSVP> comm(&channel, sensor_address);

        AccelerationSensor Acceleration_sensor(101, &comm);

        //Port port = Acceleration_sensor.shm_layout->sendRegistration();

        //Acceleration_sensor._port = port;
        //engine._port = port;


        Acceleration_sensor.start();

        // Mantém o processo principal vivo
        std::promise<void>().get_future().wait();

    } catch (const std::exception& e) {
        std::cerr << "Erro no processo AccelerationSensor: " << e.what() << std::endl;
    }
    return 0;
}
