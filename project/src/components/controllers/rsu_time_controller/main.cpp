#include "components/rsu_time_controller.hpp"
#include "api/communicator.hpp" // For Communicator
#include <iostream>
#include <future> // For std::promise
#include <stdexcept>

/**
 * @brief Main entry point for the RSU Time Controller executable.
 * This process will only be launched on the RSU VM.
 */
int main() {
    try {
        // 1. Create the communicator.
        Communicator<RT_CSVP> comm(false);

        // 2. Create the RSU component.
        RsuTimeController rsu_controller(&comm);
        std::cout << "[Main] RSU Time Controller process initialized successfully" << std::endl;
        
        // 3. Start the component.
        rsu_controller.start();

        // 4. Wait indefinitely.
        std::promise<void>().get_future().wait();
        std::cout << "[Main] RSU Time Controller process is terminating." << std::endl;

    } catch (const std::exception& e) {
        std::cerr << "[Main] A critical error occurred in RSU Time Controller: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}

