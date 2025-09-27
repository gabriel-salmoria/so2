#include "AccelerationSensor.hpp"
#include "api/communicator.hpp"

#include <iostream>
#include <future>

int main() {
    try {
        Communicator<RT_CSVP> comm;

        AccelerationSensor Acceleration_sensor(&comm);
        Acceleration_sensor.start();

        // Keeps the main process alive indefinitely
        std::promise<void>().get_future().wait();

    } catch (const std::exception& e) {
        std::cerr << "Error in AccelerationSensor process: " << e.what() << std::endl;
    }
    return 0;
}
