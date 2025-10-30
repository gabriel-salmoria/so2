#pragma once

#include "components/component.hpp"
#include "api/rt_csvp.hpp"
#include "api/data_endpoint.hpp"
#include <thread>
#include <atomic>
#include <memory>

/**
 * @class RsuTimeController
 * @brief A special component that runs *only* on the RSU VM.
 *
 * Its sole purpose is to act as a Producer for the RSU_HEARTBEAT datatype,
 * which serves as the master clock reference for all other VMs.
 */
class RsuTimeController : public Component<RT_CSVP> {
public:
    explicit RsuTimeController(Communicator<RT_CSVP>* comm);
    ~RsuTimeController() override;

    // --- Component Lifecycle ---
    void initialize() override;
    void process() override;
    void shutdown() override;

    /**
     * @brief This component does not listen for messages.
     */
    void handleMessage(const Message& msg) override;

private:
    std::thread _process_thread;
    std::atomic<bool> _running;

    // The publisher endpoint for the heartbeat signal
    // We use 'int' because the payload doesn't matter, we just send 0.
    std::unique_ptr<DataEndpoint<int>> _publisher;
};
