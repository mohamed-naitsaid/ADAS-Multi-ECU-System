
#include "../backend/can/CanProtocol.h"
#include "../backend/can/VirtualCan.h"

#include <iostream>
#include <cassert>
#include <cmath>

using namespace CanProtocol;

int main()
{
    std::cout << "=== ADAS CAN UNIT TESTS ===\n\n";

    // TEST 01: CAN frame validation
    CanFrame frame{};

    frame.id = 0x100;
    assert(frame.isValid());

    frame.id = 0x800;
    assert(!frame.isValid());

    frame.id = 0x100;
    frame.dlc = 9;
    assert(!frame.isValid());

    std::cout << "[PASS] 01 - CAN frame validation\n";

    // TEST 02: Front ECU encoding
    auto front = encodeFront(100.0, true);

    assert(front.id == ID_FRONT);
    assert(front.dlc == 8);
    assert(front.data[0] == 0xE8);
    assert(front.data[1] == 0x03);
    assert(front.data[2] == 0x00);

    std::cout << "[PASS] 02 - Front ECU encoding\n";

    // TEST 03: Front ECU decoding
    auto frontData = decodeFront(front);

    assert(frontData.has_value());
    assert(frontData->sensorValid);
    assert(std::abs(frontData->distanceCm - 100.0) < 0.001);

    std::cout << "[PASS] 03 - Front ECU decoding\n";

    // TEST 04: Sensor fault detection
    auto faultyFront = encodeFront(100.0, false);
    auto faultData = decodeFront(faultyFront);

    assert(faultData.has_value());
    assert(!faultData->sensorValid);

    auto invalidDistance = decodeFront(
        encodeFront(500.0, true));

    assert(invalidDistance.has_value());
    assert(!invalidDistance->sensorValid);

    std::cout << "[PASS] 04 - Sensor fault detection\n";

    // TEST 05: Powertrain speed encoding
    auto speed = encodeSpeed(100.0);

    assert(speed.has_value());
    assert(speed->id == ID_SPEED);
    assert(speed->data[0] == 0xE8);
    assert(speed->data[1] == 0x03);

    auto decodedSpeed = decodeSpeed(*speed);

    assert(decodedSpeed.has_value());
    assert(std::abs(*decodedSpeed - 100.0) < 0.001);

    std::cout << "[PASS] 05 - Powertrain speed encoding\n";

    // TEST 06: Signed speed decoding
    auto negativeSpeed = encodeSpeed(-100.0);

    assert(negativeSpeed.has_value());
    assert(negativeSpeed->data[0] == 0x18);
    assert(negativeSpeed->data[1] == 0xFC);

    auto decodedNegative = decodeSpeed(*negativeSpeed);

    assert(decodedNegative.has_value());
    assert(std::abs(*decodedNegative + 100.0) < 0.001);

    assert(!encodeSpeed(4000.0).has_value());

    std::cout << "[PASS] 06 - Signed speed decoding\n";

    // TEST 07: CVC target command decoding
    CanFrame target{};

    target.id = ID_TARGET;

    target.data = {
        0xE8, 0x03, 0x01, 0x01,
        0x00, 0x00, 0x00, 0x00
    };

    auto targetData = decodeTarget(target);

    assert(targetData.has_value());
    assert(std::abs(targetData->speedCmps - 100.0) < 0.001);
    assert(targetData->commandFlags == 1);
    assert(targetData->modeFlags == 1);

    std::cout << "[PASS] 07 - Target command decoding\n";

    // TEST 08: AEB commands
    CanFrame aeb{};

    aeb.id = ID_AEB;

    aeb.data[0] = 0;
    assert(decodeAeb(aeb) == AebCommand::Normal);

    aeb.data[0] = 1;
    assert(decodeAeb(aeb) == AebCommand::Braking);

    aeb.data[0] = 2;
    assert(decodeAeb(aeb) == AebCommand::Hold);

    aeb.data[0] = 3;
    assert(!decodeAeb(aeb).has_value());

    std::cout << "[PASS] 08 - AEB command decoding\n";

    // TEST 09: Invalid protocol frames
    CanFrame invalid = front;

    invalid.dlc = 2;
    assert(!decodeFront(invalid).has_value());

    invalid = front;
    invalid.id = ID_SPEED;
    assert(!decodeFront(invalid).has_value());

    std::cout << "[PASS] 09 - Invalid frame rejection\n";

    // TEST 10: Virtual CAN lifecycle
    VirtualCan bus;

    assert(!bus.isOpen());
    assert(!bus.send(front));
    assert(!bus.receive().has_value());

    assert(bus.open());
    assert(bus.isOpen());

    std::cout << "[PASS] 10 - Virtual CAN lifecycle\n";

    // TEST 11: RX FIFO
    assert(bus.injectRx(front));
    assert(bus.injectRx(*speed));
    assert(bus.pendingRx() == 2);

    auto rx1 = bus.receive();
    auto rx2 = bus.receive();

    assert(rx1.has_value());
    assert(rx2.has_value());

    assert(rx1->id == ID_FRONT);
    assert(rx2->id == ID_SPEED);

    assert(!bus.receive().has_value());

    std::cout << "[PASS] 11 - RX FIFO ordering\n";

    // TEST 12: TX FIFO
    aeb.data[0] = 1;

    assert(bus.send(aeb));
    assert(bus.send(target));

    assert(bus.pendingTx() == 2);

    auto tx1 = bus.takeTx();
    auto tx2 = bus.takeTx();

    assert(tx1.has_value());
    assert(tx2.has_value());

    assert(tx1->id == ID_AEB);
    assert(tx2->id == ID_TARGET);

    assert(!bus.takeTx().has_value());

    std::cout << "[PASS] 12 - TX FIFO ordering\n";

    // TEST 13: Queue overflow
    for (std::size_t i = 0;
         i < VirtualCan::QueueCapacity;
         ++i)
    {
        assert(bus.injectRx(front));
        assert(bus.send(target));
    }

    assert(!bus.injectRx(front));
    assert(!bus.send(target));

    std::cout << "[PASS] 13 - Queue overflow protection\n";

    // TEST 14: Close and clear
    bus.close();

    assert(!bus.isOpen());
    assert(bus.pendingRx() == 0);
    assert(bus.pendingTx() == 0);
    assert(!bus.injectRx(front));
    assert(!bus.send(target));

    std::cout << "[PASS] 14 - Close and queue cleanup\n";

    std::cout << "\n=============================\n";
    std::cout << "RESULT: 14/14 TESTS PASSED\n";
    std::cout << "=============================\n";

    return 0;
}
