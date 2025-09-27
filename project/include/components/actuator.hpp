#pragma once

#include "component.hpp"

template<typename Protocol>
class Actuator : public Component<Protocol> {
protected:
    float current_state;
    float target_state;
    float max_force; // Min and Max values actuator can handle
    float min_force;

public:
    Actuator(Communicator<Protocol>* comm, float min = 0.0f, float max = 100.0f)
        : Component<Protocol>("ACTUATOR", comm), 
          current_state(0.0f), target_state(0.0f),
          min_force(min), max_force(max) {}

    virtual ~Actuator() = default;

    // --- Specific actuator methods ---
    virtual bool setTarget(float target) {
        if (target >= min_force && target <= max_force) {
            target_state = target;
            return true;
        }
        return false;
    }

    virtual float getCurrentState() const { return current_state; }
    virtual float getTargetState() const { return target_state; }

    float getMinForce() const { return min_force; }
    float getMaxForce() const { return max_force; }

};
