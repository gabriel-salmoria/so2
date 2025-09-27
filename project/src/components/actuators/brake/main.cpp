#include "Brake.hpp"
#include "api/communicator.hpp"

#include <iostream>
#include <future>

int main() {
    try {
        Communicator<RT_CSVP> comm;

        Brake Brake(&comm);
        // [TEMP] NEEDS TO SUBSCRIBE TO SPEED_INFO
        Brake.start();

        // Keeps the main process alive indefinitely
        std::promise<void>().get_future().wait();

    } catch (const std::exception& e) {
        std::cerr << "Error in Brake process: " << e.what() << std::endl;
    }
    return 0;
}
