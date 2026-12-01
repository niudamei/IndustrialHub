#include "src/simulation/demofaultpolicy.h"

#include <iostream>

#define CHECK(condition, message) \
    do { \
        if (!(condition)) { \
            std::cerr << "FAIL: " << message << std::endl; \
            return 1; \
        } \
    } while (false)

int main()
{
    using DemoFaultPolicy::Mode;

    CHECK(DemoFaultPolicy::modeFromId(QStringLiteral("delay")) == Mode::Delay,
          "delay mode is recognized");
    CHECK(DemoFaultPolicy::modeFromId(QStringLiteral("unknown")) == Mode::Normal,
          "unknown mode safely falls back to normal");
    CHECK(DemoFaultPolicy::isDemoDeviceId(QStringLiteral("demo-can-001")),
          "reserved CAN demo ID is recognized case-insensitively");
    CHECK(DemoFaultPolicy::isDemoDeviceId(QStringLiteral("DEMO-CANFD-002")),
          "reserved CAN-FD demo ID is recognized");
    CHECK(DemoFaultPolicy::isDemoDeviceId(QStringLiteral("DEMO-TCP-003")),
          "reserved TCP demo ID is recognized");
    CHECK(!DemoFaultPolicy::isDemoDeviceId(QStringLiteral("DEV001")),
          "real device IDs are never classified as demo");
    CHECK(!DemoFaultPolicy::isDemoDeviceId(QStringLiteral("DEMO-CAN-999")),
          "unknown demo-like IDs are not accepted");
    CHECK(DemoFaultPolicy::isDemoDeviceId(QStringLiteral(" DEMO-CAN-001 ")),
          "demo IDs are recognized after trimming whitespace");
    CHECK(DemoFaultPolicy::findReservedDemoIdCollision(
              QStringList{QStringLiteral("DEV001"), QStringLiteral(" demo-canfd-002 ")})
              == QStringLiteral("demo-canfd-002"),
          "legacy reserved IDs are detected after trimming and case folding");
    CHECK(DemoFaultPolicy::findReservedDemoIdCollision(
              QStringList{QStringLiteral("DEV001"), QStringLiteral("DEMO-CAN-999")}).isEmpty(),
          "ordinary and unknown demo-like IDs do not block simulator startup");
    CHECK(DemoFaultPolicy::dataSourceLabel(QStringLiteral("DEMO-CANFD-002"))
              == QStringLiteral("演示数据"),
          "reserved demo devices are labeled as demo data");
    CHECK(DemoFaultPolicy::dataSourceLabel(QStringLiteral(" DEV001 "))
              == QStringLiteral("驱动通信"),
          "non-demo device traffic is labeled as driver traffic");
    CHECK(DemoFaultPolicy::dataSourceLabel(QStringLiteral("--"))
              == QStringLiteral("系统"),
          "global events are labeled as system events");
    CHECK(DemoFaultPolicy::appliesToDevice(QString(), QStringLiteral("DEMO-CAN-001")),
          "empty target selects all demo devices");
    CHECK(DemoFaultPolicy::appliesToDevice(QStringLiteral("demo-can-001"),
                                           QStringLiteral("DEMO-CAN-001")),
          "device target comparison is case-insensitive");

    CHECK(DemoFaultPolicy::shouldDisconnect(Mode::Disconnect, QString(),
                                             QStringLiteral("DEMO-TCP-003")),
          "disconnect mode applies to all demo devices");
    CHECK(!DemoFaultPolicy::shouldDisconnect(Mode::Disconnect,
                                              QStringLiteral("DEMO-TCP-003"),
                                              QStringLiteral("DEMO-CAN-001")),
          "targeted disconnect leaves other demo devices connected");

    CHECK(DemoFaultPolicy::shouldDropRx(Mode::Drop, QString(),
                                         QStringLiteral("DEMO-CAN-001"), 3, 3),
          "every third RX frame is dropped");
    CHECK(!DemoFaultPolicy::shouldDropRx(Mode::Drop, QString(),
                                          QStringLiteral("DEMO-CAN-001"), 2, 3),
          "non-matching frame is retained");
    CHECK(!DemoFaultPolicy::shouldDropRx(Mode::Drop,
                                          QStringLiteral("DEMO-TCP-003"),
                                          QStringLiteral("DEMO-CAN-001"), 3, 3),
          "drop policy does not affect an unselected device");
    CHECK(!DemoFaultPolicy::shouldDropRx(Mode::Normal, QString(),
                                          QStringLiteral("DEMO-CAN-001"), 3, 3),
          "normal mode never drops RX frames");

    DemoFaultPolicy::InjectedDropCounters injectedDrops;
    CHECK(!injectedDrops.hasOpportunitiesFor(QStringLiteral("DEMO-CAN-001"))
              && injectedDrops.ratePercentFor(QStringLiteral("DEMO-CAN-001")) == 0.0,
          "drop rate is undefined until an eligible demo RX candidate exists");

    for (quint64 frameCount = 1; frameCount <= 6; ++frameCount) {
        const bool dropped = DemoFaultPolicy::shouldDropRx(
            Mode::Drop, QString(), QStringLiteral("DEMO-CAN-001"), frameCount, 3);
        injectedDrops.recordOpportunity(QStringLiteral("DEMO-CAN-001"), dropped);
    }
    CHECK(injectedDrops.countFor(QStringLiteral("DEMO-CAN-001")) == 2,
          "every-third-frame injection records two drops from six eligible CAN candidates");
    CHECK(injectedDrops.eligibleCountFor(QStringLiteral("DEMO-CAN-001")) == 6,
          "CAN denominator includes every candidate subject to the active drop policy");
    CHECK(injectedDrops.ratePercentFor(QStringLiteral("DEMO-CAN-001")) > 33.3
              && injectedDrops.ratePercentFor(QStringLiteral("DEMO-CAN-001")) < 33.4,
          "CAN injected drop rate is calculated from eligible candidates");

    for (quint64 frameCount = 1; frameCount <= 4; ++frameCount) {
        const bool dropped = DemoFaultPolicy::shouldDropRx(
            Mode::Drop, QStringLiteral("DEMO-CANFD-002"),
            QStringLiteral("DEMO-CANFD-002"), frameCount, 2);
        injectedDrops.recordOpportunity(QStringLiteral("DEMO-CANFD-002"), dropped);
    }
    CHECK(injectedDrops.countFor(QStringLiteral("DEMO-CANFD-002")) == 2,
          "CAN-FD injected drops remain independent from CAN");
    CHECK(injectedDrops.eligibleCountFor(QStringLiteral("DEMO-CANFD-002")) == 4,
          "CAN-FD counts only frames subject to its selected drop policy");
    CHECK(injectedDrops.ratePercentFor(QStringLiteral("DEMO-CANFD-002")) == 50.0,
          "CAN-FD injected drop rate uses its own denominator");

    injectedDrops.record(QStringLiteral("DEMO-TCP-003"));
    CHECK(injectedDrops.countFor(QStringLiteral("DEMO-TCP-003")) == 1
              && injectedDrops.eligibleCountFor(QStringLiteral("DEMO-TCP-003")) == 1,
          "compatibility record helper counts one deliberate drop opportunity");
    CHECK(injectedDrops.ratePercentFor(QStringLiteral("DEMO-TCP-003")) == 100.0,
          "a single injected drop among one eligible TCP candidate is 100 percent");

    injectedDrops.recordOpportunity(QStringLiteral("DEV001"), true);
    injectedDrops.recordOpportunity(QStringLiteral("DEMO-CAN-999"), false);
    CHECK(injectedDrops.countFor(QStringLiteral("DEV001")) == 0
              && injectedDrops.eligibleCountFor(QStringLiteral("DEV001")) == 0,
          "real driver IDs cannot enter demo drop-rate statistics");
    CHECK(injectedDrops.total() == 5 && injectedDrops.eligibleTotal() == 11,
          "aggregate counts include only valid candidates and injected drops");
    CHECK(injectedDrops.totalRatePercent() > 45.4
              && injectedDrops.totalRatePercent() < 45.5,
          "aggregate injected drop rate uses the aggregate eligible denominator");
    CHECK(!injectedDrops.hasOpportunitiesFor(QStringLiteral("DEMO-CAN-999")),
          "unknown demo-like IDs do not create eligible RX candidates");

    CHECK(DemoFaultPolicy::rxDelayMs(Mode::Delay, QString(),
                                      QStringLiteral("DEMO-CANFD-002"), 750) == 750,
          "delay mode returns the configured RX delay");
    CHECK(DemoFaultPolicy::rxDelayMs(Mode::Delay,
                                      QStringLiteral("DEMO-TCP-003"),
                                      QStringLiteral("DEMO-CANFD-002"), 750) == 0,
          "delay does not affect an unselected device");
    CHECK(DemoFaultPolicy::rxDelayMs(Mode::Delay, QString(),
                                      QStringLiteral("DEMO-CANFD-002"), 0) == 0,
          "non-positive delay is disabled");

    std::cout << "ALL DEMO FAULT POLICY TESTS PASSED." << std::endl;
    return 0;
}
