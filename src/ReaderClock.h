#pragma once

namespace ReaderClock {
void applyTimezone();
void startNtp();
bool synced();
void service();
void releaseBootWifi();
}
