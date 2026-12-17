
#include "../backend/can/CanSafetySupervisor.h"

#include <iostream>
#include <cassert>
#include <string>

using State = CanSafetySupervisor::State;

int main()
{
    std::cout << "=== CAN SAFETY SUPERVISOR TESTS ===\n\n";

    CanSafetySupervisor supervisor;

    // TEST 01: Initial state

    assert(supervisor.state() == State::Startup);
    assert(!supervisor.drivingAllowed());

    std::cout << "[PASS] 01 - Startup state\n";

    // TEST 02: Healthy communication

    supervisor.update(true, false, false);

    assert(supervisor.state() == State::Normal);
    assert(supervisor.drivingAllowed());

    std::cout << "[PASS] 02 - Normal operation\n";

    // TEST 03: Communication loss

    supervisor.update(false, false, false);

    assert(supervisor.state() == State::Degraded);
    assert(!supervisor.drivingAllowed());

    std::cout << "[PASS] 03 - Communication loss\n";

    // TEST 04: Reset during communication failure

    supervisor.update(false, true, true);

    assert(supervisor.state() == State::Degraded);
    assert(!supervisor.drivingAllowed());

    std::cout << "[PASS] 04 - Reset during failure rejected\n";

    // TEST 05: Communication recovery

    supervisor.update(true, false, false);

    assert(supervisor.state() == State::AwaitingReset);
    assert(!supervisor.drivingAllowed());

    std::cout << "[PASS] 05 - Communication recovery\n";

    // TEST 06: No automatic restart

    supervisor.update(true, true, false);

    assert(supervisor.state() == State::AwaitingReset);
    assert(!supervisor.drivingAllowed());

    std::cout << "[PASS] 06 - Automatic restart inhibited\n";

    // TEST 07: Unsafe reset

    supervisor.update(true, false, true);

    assert(supervisor.state() == State::AwaitingReset);
    assert(!supervisor.drivingAllowed());

    std::cout << "[PASS] 07 - Unsafe reset rejected\n";

    // TEST 08: Valid reset

    supervisor.update(true, true, true);

    assert(supervisor.state() == State::Normal);
    assert(supervisor.drivingAllowed());

    std::cout << "[PASS] 08 - Safe reset accepted\n";

    // TEST 09: Repeated communication failure

    supervisor.update(false, false, false);
    supervisor.update(true, false, false);

    assert(supervisor.state() == State::AwaitingReset);

    supervisor.update(false, false, false);

    assert(supervisor.state() == State::Degraded);
    assert(!supervisor.drivingAllowed());

    std::cout << "[PASS] 09 - Repeated communication failure\n";

    // TEST 10: Failure at startup

    CanSafetySupervisor startupFailure;

    startupFailure.update(false, false, false);

    assert(startupFailure.state() == State::Degraded);
    assert(!startupFailure.drivingAllowed());

    std::cout << "[PASS] 10 - Startup failure\n";

    // TEST 11: Reset during communication recovery

    startupFailure.update(true, true, true);

    assert(startupFailure.state() == State::AwaitingReset);
    assert(!startupFailure.drivingAllowed());

    std::cout << "[PASS] 11 - Recovery reset rejected\n";

    // TEST 12: Communication loss has priority

    startupFailure.update(false, true, true);

    assert(startupFailure.state() == State::Degraded);
    assert(!startupFailure.drivingAllowed());

    assert(std::string(startupFailure.stateName())
           == "DEGRADED");

    std::cout << "[PASS] 12 - Communication failure priority\n";

    std::cout << "\n=============================\n";
    std::cout << "RESULT: 12/12 TESTS PASSED\n";
    std::cout << "=============================\n";

    return 0;
}
