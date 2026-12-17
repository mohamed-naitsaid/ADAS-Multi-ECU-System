
#include "../backend/can/CanDiagnostics.h"

#include <iostream>
#include <cassert>
#include <chrono>

using namespace CanProtocol;
using namespace std::chrono_literals;

int main()
{
    std::cout << "=== CAN TIMEOUT EVENT TESTS ===\n\n";

    CanDiagnostics diag;

    const auto t0 = CanDiagnostics::Clock::now();

    const auto front = encodeFront(400.0, true);
    const auto speed = encodeSpeed(100.0);

    assert(speed.has_value());

    // TEST 01: Initial state

    assert(diag.timeoutEvents() == 0);

    diag.pollTimeouts(t0);

    assert(diag.timeoutEvents() == 0);

    std::cout << "[PASS] 01 - Initial state\n";

    // TEST 02: Normal communication

    assert(diag.recordRx(front, t0));
    assert(diag.recordRx(*speed, t0));

    diag.pollTimeouts(t0);

    assert(diag.timeoutEvents() == 0);

    std::cout << "[PASS] 02 - Normal communication\n";

    // TEST 03: Before timeout threshold

    assert(diag.recordRx(*speed, t0 + 99ms));

    diag.pollTimeouts(t0 + 99ms);

    assert(diag.timeoutEvents() == 0);

    std::cout << "[PASS] 03 - Before timeout threshold\n";

    // TEST 04: Front ECU timeout

    diag.pollTimeouts(t0 + 100ms);

    assert(diag.timeoutEvents() == 1);

    assert(diag.stats(ID_FRONT)->timeoutActive);
    assert(diag.stats(ID_FRONT)->timeoutCount == 1);

    std::cout << "[PASS] 04 - Front ECU timeout\n";

    // TEST 05: Persistent failure

    assert(diag.recordRx(*speed, t0 + 150ms));

    diag.pollTimeouts(t0 + 150ms);
    diag.pollTimeouts(t0 + 200ms);

    assert(diag.timeoutEvents() == 1);

    std::cout << "[PASS] 05 - No duplicate timeout event\n";

    // TEST 06: Powertrain ECU timeout

    diag.pollTimeouts(t0 + 250ms);

    assert(diag.timeoutEvents() == 2);

    assert(diag.stats(ID_SPEED)->timeoutActive);

    std::cout << "[PASS] 06 - Powertrain ECU timeout\n";

    // TEST 07: Communication recovery

    assert(diag.recordRx(front, t0 + 300ms));
    assert(diag.recordRx(*speed, t0 + 300ms));

    diag.pollTimeouts(t0 + 300ms);

    assert(!diag.stats(ID_FRONT)->timeoutActive);
    assert(!diag.stats(ID_SPEED)->timeoutActive);

    assert(diag.timeoutEvents() == 2);

    std::cout << "[PASS] 07 - Communication recovery\n";

    // TEST 08: Repeated Front ECU failure

    assert(diag.recordRx(*speed, t0 + 400ms));

    diag.pollTimeouts(t0 + 400ms);

    assert(diag.timeoutEvents() == 3);

    std::cout << "[PASS] 08 - Repeated timeout event\n";

    // TEST 09: Individual counters

    assert(diag.stats(ID_FRONT)->timeoutCount == 2);
    assert(diag.stats(ID_SPEED)->timeoutCount == 1);

    assert(diag.errorCount() == 0);

    std::cout << "[PASS] 09 - Individual timeout counters\n";

    // TEST 10: TX excluded from timeout monitoring

    CanFrame aeb{};
    aeb.id = ID_AEB;

    CanFrame target{};
    target.id = ID_TARGET;

    assert(diag.recordTx(aeb, t0 + 400ms));
    assert(diag.recordTx(target, t0 + 400ms));

    assert(diag.recordRx(front, t0 + 1000ms));
    assert(diag.recordRx(*speed, t0 + 1000ms));

    diag.pollTimeouts(t0 + 1000ms);

    assert(diag.stats(ID_AEB)->timeoutCount == 0);
    assert(diag.stats(ID_TARGET)->timeoutCount == 0);

    assert(diag.timeoutEvents() == 3);

    std::cout << "[PASS] 10 - TX timeout exclusion\n";

    std::cout << "\n=============================\n";
    std::cout << "RESULT: 10/10 TESTS PASSED\n";
    std::cout << "=============================\n";

    return 0;
}
