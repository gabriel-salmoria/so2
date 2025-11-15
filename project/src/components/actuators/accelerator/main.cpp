#include "Accelerator.hpp"
#include "api/communicator.hpp"

#include <iostream>
#include <future>

int main() {
    try {
        Communicator<RT_CSVP> comm;

        Accelerator accelerator(&comm);
        accelerator.start();

        std::promise<void>().get_future().wait();

    } catch (const std::exception& e) {
        std::cerr << "Error in Accelerator process: " << e.what() << std::endl;
    }
    return 0;
}