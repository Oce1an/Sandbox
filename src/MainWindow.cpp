#include "MainWindow.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QWidget>
#include <QMessageBox>
#include <QShortcut>
#include <QFrame>
#include <QStatusBar>
#include <algorithm>

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("Песочница"));
    setMinimumSize(800, 600);
    setupUi();
    setupShortcuts();
    selectPaletteIndex(3);
    refreshStats();
    showMaximized();
}

void MainWindow::setupUi()
{
    auto* central = new QWidget(this);
    auto* rootLayout = new QVBoxLayout(central);
    rootLayout->setContentsMargins(4, 4, 4, 4);
    rootLayout->setSpacing(4);

    auto* toolbar = new QFrame(central);
    toolbar->setFrameShape(QFrame::StyledPanel);
    auto* toolLayout = new QHBoxLayout(toolbar);
    toolLayout->setSpacing(4);

    m_pauseBtn = new QPushButton(QStringLiteral("Пауза"), toolbar);
    m_pauseBtn->setCheckable(true);
    connect(m_pauseBtn, &QPushButton::toggled, this, [this](bool on) {
        m_canvas->simulation().setPaused(on);
        m_pauseBtn->setText(on ? QStringLiteral("Играть") : QStringLiteral("Пауза"));
    });
    toolLayout->addWidget(m_pauseBtn);

    auto* clearBtn = new QPushButton(QStringLiteral("Очистить"), toolbar);
    connect(clearBtn, &QPushButton::clicked, this, &MainWindow::onClearWorld);
    toolLayout->addWidget(clearBtn);

    toolLayout->addStretch();

    auto* hintLabel = new QLabel(
        QStringLiteral("ЛКМ — рисовать | ПКМ — ластик | Колёсико — размер кисти"),
        toolbar);
    hintLabel->setStyleSheet(QStringLiteral("color: #888; font-size: 11px;"));
    toolLayout->addWidget(hintLabel);

    rootLayout->addWidget(toolbar);

    m_canvas = new SandboxWidget(central);
    connect(m_canvas, &SandboxWidget::statsChanged, this, &MainWindow::refreshStats);
    connect(m_canvas, &SandboxWidget::materialChanged, this, &MainWindow::onMaterialChanged);
    rootLayout->addWidget(m_canvas, 1);

    auto* materialPanel = new QFrame(central);
    materialPanel->setFrameShape(QFrame::StyledPanel);
    auto* materialLayout = new QHBoxLayout(materialPanel);
    materialLayout->setContentsMargins(8, 6, 8, 6);
    materialLayout->setSpacing(6);

    m_statsLabel = new QLabel(materialPanel);
    m_statsLabel->setMinimumWidth(120);
    m_statsLabel->setStyleSheet(QStringLiteral("font-family: Consolas, monospace; color: #ddd;"));
    materialLayout->addWidget(m_statsLabel);

    materialLayout->addStretch();

    m_materialGroup = new QButtonGroup(this);
    m_materialGroup->setExclusive(true);

    for (int i = 0; i < kPaletteSize; ++i) {
        const Material mat = kPalette[i];
        const auto& info = materialInfo(mat);
        auto* btn = new QPushButton(info.name, materialPanel);
        btn->setCheckable(true);
        btn->setMinimumSize(92, 34);
        btn->setToolTip(info.name);
        const QString textColor = info.color.lightness() > 128 ? QStringLiteral("#111") : QStringLiteral("#fff");
        const QString style = QStringLiteral(
            "QPushButton { background-color: %1; border: 2px solid #333; border-radius: 4px; color: %2; font-weight: bold; padding: 4px 10px; }"
            "QPushButton:checked { border: 3px solid #fff; }"
            "QPushButton:hover { border-color: #bbb; }").arg(info.color.name(), textColor);
        btn->setStyleSheet(style);
        m_materialGroup->addButton(btn, i);
        m_materialButtons.append(btn);
        materialLayout->addWidget(btn);
        connect(btn, &QPushButton::clicked, this, [this, i]() { selectPaletteIndex(i); });
    }

    materialLayout->addStretch();
    rootLayout->addWidget(materialPanel);

    setCentralWidget(central);

    statusBar()->showMessage(QStringLiteral(
        "Space - pause | R - reset | Mouse wheel - brush size"));
}

void MainWindow::setupShortcuts()
{
    new QShortcut(QKeySequence(Qt::Key_Space), this, SLOT(onTogglePause()));
    new QShortcut(QKeySequence(Qt::Key_R), this, SLOT(onClearWorld()));
}

bool MainWindow::eventFilter(QObject* obj, QEvent* event)
{
    Q_UNUSED(obj);
    Q_UNUSED(event);
    return QMainWindow::eventFilter(obj, event);
}

void MainWindow::selectPaletteIndex(int index)
{
    index = std::clamp(index, 0, kPaletteSize - 1);
    m_canvas->setSelectedMaterial(kPalette[index]);
    if (index < m_materialButtons.size())
        m_materialButtons[index]->setChecked(true);
    onMaterialChanged(kPalette[index]);
}

int MainWindow::paletteIndexFor(Material m) const
{
    for (int i = 0; i < kPaletteSize; ++i) {
        if (kPalette[i] == m)
            return i;
    }
    return 0;
}

void MainWindow::onMaterialClicked(int index)
{
    selectPaletteIndex(index);
}

void MainWindow::onClearWorld()
{
    const auto answer = QMessageBox::question(
        this,
        QStringLiteral("Очистить мир?"),
        QStringLiteral("Удалить все частицы с поля?"),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);
    if (answer == QMessageBox::Yes) {
        m_canvas->simulation().clear();
        m_canvas->update();
        refreshStats();
    }
}

void MainWindow::onTogglePause()
{
    m_pauseBtn->setChecked(!m_pauseBtn->isChecked());
}

void MainWindow::refreshStats()
{
    const int fps = m_canvas->fps();
    const bool paused = m_canvas->simulation().isPaused();
    m_statsLabel->setText(
        QStringLiteral("Ticks/s: %1 %2")
            .arg(fps));
}

void MainWindow::onMaterialChanged(Material m)
{
    Q_UNUSED(m);
    refreshStats();
}
