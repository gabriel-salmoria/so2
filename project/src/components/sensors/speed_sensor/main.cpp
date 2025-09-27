#include "SpeedSensor.hpp"
#include "api/communicator.hpp"

#include <iostream>
#include <future>

int main() {
    try {
        Communicator<RT_CSVP> comm;

        SpeedSensor speed_sensor(&comm);
        speed_sensor.start();

        // Keeps the main process alive indefinitely
        std::promise<void>().get_future().wait();

    } catch (const std::exception& e) {
        std::cerr << "Error in SpeedSensor process: " << e.what() << std::endl;
    }
    return 0;
}
