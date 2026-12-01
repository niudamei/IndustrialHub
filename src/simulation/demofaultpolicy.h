#ifndef DEMOFAULTPOLICY_H
#define DEMOFAULTPOLICY_H

#include <QHash>
#include <QString>
#include <QStringList>
#include <QtGlobal>

namespace DemoFaultPolicy {

enum class Mode
{
    Normal,
    Drop,
    Disconnect,
    Delay
};

inline Mode modeFromId(const QString &id)
{
    const QString normalized = id.trimmed().toCaseFolded();
    if (normalized == QStringLiteral("drop"))
        return Mode::Drop;
    if (normalized == QStringLiteral("disconnect"))
        return Mode::Disconnect;
    if (normalized == QStringLiteral("delay"))
        return Mode::Delay;
    return Mode::Normal;
}

inline bool isDemoDeviceId(const QString &deviceId)
{
    const QString normalized = deviceId.trimmed();
    return normalized.compare(QStringLiteral("DEMO-CAN-001"), Qt::CaseInsensitive) == 0
        || normalized.compare(QStringLiteral("DEMO-CANFD-002"), Qt::CaseInsensitive) == 0
        || normalized.compare(QStringLiteral("DEMO-TCP-003"), Qt::CaseInsensitive) == 0;
}

inline QString findReservedDemoIdCollision(const QStringList &registeredDeviceIds)
{
    for (const QString &deviceId : registeredDeviceIds) {
        const QString normalized = deviceId.trimmed();
        if (isDemoDeviceId(normalized))
            return normalized;
    }
    return {};
}

inline QString dataSourceLabel(const QString &deviceId)
{
    const QString normalized = deviceId.trimmed();
    if (normalized.isEmpty() || normalized == QStringLiteral("--"))
        return QStringLiteral("系统");
    return isDemoDeviceId(normalized)
        ? QStringLiteral("演示数据")
        : QStringLiteral("驱动通信");
}

inline bool appliesToDevice(const QString &targetDeviceId, const QString &deviceId)
{
    return targetDeviceId.trimmed().isEmpty()
        || targetDeviceId.compare(deviceId, Qt::CaseInsensitive) == 0;
}

inline bool shouldDisconnect(Mode mode,
                             const QString &targetDeviceId,
                             const QString &deviceId)
{
    return mode == Mode::Disconnect
        && appliesToDevice(targetDeviceId, deviceId);
}

inline bool shouldDropRx(Mode mode,
                         const QString &targetDeviceId,
                         const QString &deviceId,
                         quint64 frameCount,
                         int dropEvery)
{
    if (mode != Mode::Drop
        || !appliesToDevice(targetDeviceId, deviceId)
        || frameCount == 0) {
        return false;
    }

    const quint64 interval = static_cast<quint64>(dropEvery > 0 ? dropEvery : 1);
    return frameCount % interval == 0;
}

inline int rxDelayMs(Mode mode,
                     const QString &targetDeviceId,
                     const QString &deviceId,
                     int configuredDelayMs)
{
    if (mode != Mode::Delay
        || !appliesToDevice(targetDeviceId, deviceId)
        || configuredDelayMs <= 0) {
        return 0;
    }

    return configuredDelayMs;
}

class InjectedDropCounters
{
public:
    // Record one RX candidate frame that was subject to the selected demo drop policy.
    // Real devices and frames outside the active Drop target are rejected by the caller.
    void recordOpportunity(const QString &deviceId, bool injectedDrop)
    {
        if (!isDemoDeviceId(deviceId))
            return;

        const QString key = deviceId.trimmed().toCaseFolded();
        ++m_eligiblePerDevice[key];
        ++m_eligibleTotal;
        if (injectedDrop) {
            ++m_droppedPerDevice[key];
            ++m_droppedTotal;
        }
    }

    // Compatibility helper: one recorded drop is also one eligible candidate frame.
    void record(const QString &deviceId)
    {
        recordOpportunity(deviceId, true);
    }

    quint64 countFor(const QString &deviceId) const
    {
        if (!isDemoDeviceId(deviceId))
            return 0;

        return m_droppedPerDevice.value(deviceId.trimmed().toCaseFolded(), 0);
    }

    quint64 eligibleCountFor(const QString &deviceId) const
    {
        if (!isDemoDeviceId(deviceId))
            return 0;

        return m_eligiblePerDevice.value(deviceId.trimmed().toCaseFolded(), 0);
    }

    bool hasOpportunitiesFor(const QString &deviceId) const
    {
        return eligibleCountFor(deviceId) > 0;
    }

    double ratePercentFor(const QString &deviceId) const noexcept
    {
        const quint64 eligible = eligibleCountFor(deviceId);
        if (eligible == 0)
            return 0.0;

        return 100.0 * static_cast<double>(countFor(deviceId))
            / static_cast<double>(eligible);
    }

    quint64 total() const noexcept
    {
        return m_droppedTotal;
    }

    quint64 eligibleTotal() const noexcept
    {
        return m_eligibleTotal;
    }

    double totalRatePercent() const noexcept
    {
        if (m_eligibleTotal == 0)
            return 0.0;

        return 100.0 * static_cast<double>(m_droppedTotal)
            / static_cast<double>(m_eligibleTotal);
    }

private:
    QHash<QString, quint64> m_droppedPerDevice;
    QHash<QString, quint64> m_eligiblePerDevice;
    quint64 m_droppedTotal = 0;
    quint64 m_eligibleTotal = 0;
};

} // namespace DemoFaultPolicy

#endif // DEMOFAULTPOLICY_H
