
#include "../backend/can/CanDiagnostics.h"

#include <iostream>
#include <cassert>
#include <chrono>

using namespace CanProtocol;
using namespace std::chrono_literals;

int main()
{
    std::cout << "=== CAN DIAGNOSTICS UNIT TESTS ===\n\n";

    CanDiagnostics diag;

    const auto t0 = CanDiagnostics::Clock::now();

    // TEST 01: Initial state
    assert(diag.rxCount() == 0);
    assert(diag.txCount() == 0);
    assert(diag.errorCount() == 0);

    assert(!diag.isFresh(ID_FRONT, t0));
    assert(!diag.ageMs(ID_FRONT, t0).has_value());

    std::cout << "[PASS] 01 - Initial state\n";

    // TEST 02: RX counters
    auto front = encodeFront(100.0, true);
    auto speed = encodeSpeed(100.0);

    assert(speed.has_value());

    assert(diag.recordRx(front, t0));
    assert(diag.recordRx(*speed, t0));

    assert(diag.rxCount() == 2);
    assert(diag.stats(ID_FRONT)->count == 1);
    assert(diag.stats(ID_SPEED)->count == 1);

    std::cout << "[PASS] 02 - RX counters\n";

    // TEST 03: TX counters
    CanFrame aeb{};
    aeb.id = ID_AEB;

    CanFrame target{};
    target.id = ID_TARGET;

    target.data = {
        0xE8, 0x03, 0x01, 0x01,
        0x00, 0x00, 0x00, 0x00
    };

    assert(diag.recordTx(aeb, t0));
    assert(diag.recordTx(target, t0));

    assert(diag.txCount() == 2);
    assert(diag.stats(ID_AEB)->count == 1);
    assert(diag.stats(ID_TARGET)->count == 1);

    std::cout << "[PASS] 03 - TX counters\n";

    // TEST 04: Last frame storage
    const auto* stats = diag.stats(ID_FRONT);

    assert(stats != nullptr);
    assert(stats->lastFrame.has_value());
    assert(stats->lastFrame->data == front.data);

    std::cout << "[PASS] 04 - Last frame storage\n";

    // TEST 05: Frame age
    assert(diag.ageMs(ID_FRONT, t0) == 0);

    assert(diag.ageMs(
        ID_FRONT, t0 + 50ms) == 50);

    std::cout << "[PASS] 05 - Frame age calculation\n";

    // TEST 06: Timeout boundary
    assert(diag.isFresh(ID_FRONT, t0 + 99ms));

    assert(!diag.isFresh(ID_FRONT, t0 + 100ms));

    assert(!diag.isFresh(ID_FRONT, t0 + 150ms));

    std::cout << "[PASS] 06 - Timeout detection\n";

    // TEST 07: Communication recovery
    auto newFront = encodeFront(200.0, true);

    assert(diag.recordRx(newFront, t0 + 200ms));

    assert(diag.isFresh(ID_FRONT, t0 + 200ms));

    assert(diag.ageMs(ID_FRONT, t0 + 200ms) == 0);

    assert(diag.stats(ID_FRONT)->count == 2);

    assert(diag.stats(ID_FRONT)
               ->lastFrame->data == newFront.data);

    std::cout << "[PASS] 07 - Communication recovery\n";

    // TEST 08: Unknown CAN identifier
    CanFrame unknown{};
    unknown.id = 0x555;

    assert(!diag.recordRx(unknown, t0 + 210ms));
    assert(diag.errorCount() == 1);

    std::cout << "[PASS] 08 - Unknown CAN ID rejection\n";

    // TEST 09: Invalid DLC
    CanFrame invalid = front;
    invalid.dlc = 2;

    assert(!diag.recordRx(invalid, t0 + 220ms));
    assert(diag.errorCount() == 2);

    std::cout << "[PASS] 09 - Invalid DLC rejection\n";

    // TEST 10: Invalid direction
    assert(!diag.recordTx(front, t0 + 230ms));
    assert(diag.errorCount() == 3);

    assert(diag.rxCount() == 3);
    assert(diag.txCount() == 2);

    // Rejected frames must not refresh timestamps
    assert(diag.ageMs(
        ID_FRONT, t0 + 230ms) == 30);

    std::cout << "[PASS] 10 - Invalid direction rejection\n";

    std::cout << "\n=============================\n";
    std::cout << "RESULT: 10/10 TESTS PASSED\n";
    std::cout << "=============================\n";

    return 0;
}
