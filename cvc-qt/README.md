# CVC Qt application

Final supplied Raspberry Pi 5 source snapshot. Qt 6.8, C++17, QML, SocketCAN. The integrated bench profile supports a 12–100 cm/s driver target and continuous operation with safety stops.

This public-source package intentionally excludes the original graphical assets and Simulink-generated code pending redistribution-rights review. To build, restore the authorized files from the original local archive under assets/ and backend/generated/ as referenced by CMakeLists.txt. The supplied source is unchanged; no independent build verification was performed.

The physical bench requires secured raised wheels, an independent power cutoff, and appropriately rated current-limited power. Use DRY mode with motor power disconnected first. Not intended for road use.
