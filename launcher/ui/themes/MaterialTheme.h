#pragma once
#include "FusionTheme.h"

class MaterialTheme final : public FusionTheme {
    bool dark;
public:
    explicit MaterialTheme(bool darkMode) : dark(darkMode) {}
    QString id() override { return dark ? "material-you-dark" : "material-you-light"; }
    QString name() override;
    QString tooltip() override { return name(); }
    bool hasStyleSheet() override { return true; }
    QString appStyleSheet() override;
    QPalette colorScheme() override;
    double fadeAmount() override { return 0.53; }
    QColor fadeColor() override { return dark ? QColor("#191919") : QColor("#f8f9ff"); }
    static void symbol(class QPushButton* button, ushort code);
    void apply(bool initial) override;
};
