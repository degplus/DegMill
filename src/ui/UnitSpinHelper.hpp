// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "core/AppSettings.hpp"
#include <QDoubleSpinBox>
#include <QSignalBlocker>
#include <algorithm>
#include <cmath>

namespace degmill::ui {

enum class SpinUnitKind {
    FineLength,
    CoarseLength,
    FeedRate,
    Acceleration
};

namespace UnitSpinHelper {

inline int decimalsFor(SpinUnitKind kind, core::Unit unit) noexcept {
    if (kind == SpinUnitKind::FeedRate || kind == SpinUnitKind::Acceleration) {
        return (unit == core::Unit::Inches) ? 2 : 1;
    }
    return core::AppSettings::decimalsForUnit(unit);
}

inline QString suffixFor(SpinUnitKind kind, core::Unit unit) {
    if (kind == SpinUnitKind::FeedRate) {
        return core::AppSettings::rateSuffixForUnit(unit);
    }
    if (kind == SpinUnitKind::Acceleration) {
        return core::AppSettings::accelSuffixForUnit(unit);
    }
    return core::AppSettings::suffixForUnit(unit);
}

inline double singleStepFor(SpinUnitKind kind, double stepMm, core::Unit unit) noexcept {
    if (unit == core::Unit::Millimeters) {
        return stepMm;
    }
    switch (kind) {
        case SpinUnitKind::FineLength:
            if (stepMm <= 0.02) return 0.001;
            if (stepMm < 0.1) return 0.005;
            return 0.0625;
        case SpinUnitKind::CoarseLength:
            if (stepMm >= 5.0) return 0.25;
            return 0.1;
        case SpinUnitKind::FeedRate:
            return (stepMm >= 250.0) ? 10.0 : 5.0;
        case SpinUnitKind::Acceleration:
            return 5.0;
    }
    return 0.1;
}

inline void configure(QDoubleSpinBox* spin,
                      SpinUnitKind kind,
                      double minMm,
                      double maxMm,
                      double stepMm,
                      core::Unit unit) {
    if (!spin) return;
    const QSignalBlocker blocker(spin);
    spin->setRange(core::AppSettings::mmToUnit(minMm, unit),
                   core::AppSettings::mmToUnit(maxMm, unit));
    spin->setDecimals(decimalsFor(kind, unit));
    spin->setSingleStep(singleStepFor(kind, stepMm, unit));
    spin->setSuffix(suffixFor(kind, unit));
}

inline double readMm(const QDoubleSpinBox* spin, core::Unit unit) noexcept {
    return spin ? core::AppSettings::unitToMm(spin->value(), unit) : 0.0;
}

inline void writeMm(QDoubleSpinBox* spin, double valMm, core::Unit unit, bool blockSignals = false) {
    if (!spin) return;
    if (blockSignals) {
        const QSignalBlocker blocker(spin);
        spin->setValue(core::AppSettings::mmToUnit(valMm, unit));
    } else {
        spin->setValue(core::AppSettings::mmToUnit(valMm, unit));
    }
}

inline void convertUnits(QDoubleSpinBox* spin,
                         SpinUnitKind kind,
                         double minMm,
                         double maxMm,
                         double stepMm,
                         core::Unit prevUnit,
                         core::Unit nextUnit) {
    if (!spin) return;
    const double valMm = readMm(spin, prevUnit);
    const QSignalBlocker blocker(spin);
    spin->setRange(core::AppSettings::mmToUnit(minMm, nextUnit),
                   core::AppSettings::mmToUnit(maxMm, nextUnit));
    spin->setDecimals(decimalsFor(kind, nextUnit));
    spin->setSingleStep(singleStepFor(kind, stepMm, nextUnit));
    spin->setSuffix(suffixFor(kind, nextUnit));
    spin->setValue(core::AppSettings::mmToUnit(valMm, nextUnit));
}

} // namespace UnitSpinHelper

} // namespace degmill::ui
