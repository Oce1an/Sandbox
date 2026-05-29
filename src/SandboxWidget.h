#pragma once

#include "Simulation.h"

#include <QWidget>
#include <QTimer>
#include <QPoint>
#include <QPointF>
#include <QRectF>
#include <QElapsedTimer>

class SandboxWidget : public QWidget
{
    Q_OBJECT

public:
    explicit SandboxWidget(QWidget* parent = nullptr);

    Simulation& simulation() { return m_sim; }
    const Simulation& simulation() const { return m_sim; }

    Material selectedMaterial() const { return m_selected; }
    void setSelectedMaterial(Material m);

    int brushRadius() const { return m_brushRadius; }
    void setBrushRadius(int r);

    int fps() const { return m_fps; }

signals:
    void statsChanged();
    void materialChanged(Material m);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;

private:
    QRectF simViewport() const;
    QPointF gridToScreen(const QPoint& grid) const;
    QPoint gridPos(const QPointF& screenPos) const;
    void applyBrush(const QPoint& grid, bool erase);
    void stepPhysics();
    void updateFpsCounter();
    void drawBrushOutline(QPainter& p) const;

    Simulation m_sim;
    QTimer m_physicsTimer;
    QElapsedTimer m_fpsClock;
    QElapsedTimer m_renderClock;
    Material m_selected = Material::Sand;
    int m_brushRadius = 3;
    bool m_painting = false;
    bool m_erasing = false;
    int m_stepsThisSecond = 0;
    int m_fps = 0;
};
