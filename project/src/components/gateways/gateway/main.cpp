#include "gateway.hpp"
#include "api/communicator.hpp" // Único include da API necessário
#include <iostream>
#include <future> // Para manter o processo vivo

#include "api/sptp.hpp"        
#include "api/nic.hpp"

int main() {

    try {
        // 1. Create the communicator, passing 'true' to enable the network stack.
        Communicator<RT_CSVP> comm(true);

        // 2. Create the gateway component.
        Gateway gateway(&comm);
        std::cout << "[Main] Gateway process initialized successfully" << std::endl;
        gateway.start(); // The gateway's internal logic will run in its own threads.

        std::promise<void>().get_future().wait();
        std::cout << "[Main] Gateway process is terminating." << std::endl;

    } catch (const std::exception& e) {
        std::cerr << "[Main] A critical error occurred: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
