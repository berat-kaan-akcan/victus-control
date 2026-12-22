#include "charge.h"
#include "sysfs.h"

bool ChargePolicy::pause(const Settings &s, std::optional<int> percent)
{
    if (!s.chargeLimitEnabled || s.chargeStop >= 100 || !percent) {
        m_paused = true;
        return false;
    }
    if (*percent >= s.chargeStop)
        m_paused = true;
    else if (*percent <= s.chargeStart)
        m_paused = false;
    return m_paused;
}

ChargeDevice::ChargeDevice(const QString &root)
    : m_path(root + "/sys/devices/platform/victus-battery/charge_mode")
{
}

bool ChargeDevice::present() const { return QFile::exists(m_path); }

QString ChargeDevice::apply(bool pause, bool verify)
{
    if (!present()) {
        m_last.reset(); // write again when the driver comes back
        return {};
    }
    if (m_last == pause && (!verify || (slurp(m_path) == "inhibit") == pause))
        return {};
    if (!spit(m_path, QByteArray(pause ? "inhibit" : "auto"))) {
        m_last.reset();
        return QStringLiteral("could not set the charge mode");
    }
    m_last = pause;
    return {};
}
