#pragma once

#include "SandboxWidget.h"
#include "Material.h"

#include <QMainWindow>
#include <QPushButton>
#include <QLabel>
#include <QButtonGroup>

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);

protected:
    bool eventFilter(QObject* obj, QEvent* event) override;

private slots:
    void onMaterialClicked(int index);
    void onClearWorld();
    void onTogglePause();
    void refreshStats();
    void onMaterialChanged(Material m);

private:
    void setupUi();
    void setupShortcuts();
    void selectPaletteIndex(int index);
    int paletteIndexFor(Material m) const;

    SandboxWidget* m_canvas = nullptr;
    QLabel* m_statsLabel = nullptr;
    QPushButton* m_pauseBtn = nullptr;
    QButtonGroup* m_materialGroup = nullptr;
    QVector<QPushButton*> m_materialButtons;
};
