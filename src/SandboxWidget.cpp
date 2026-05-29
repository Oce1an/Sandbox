#include "SandboxWidget.h"

#include <QPainter>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QCursor>
#include <algorithm>

SandboxWidget::SandboxWidget(QWidget* parent)
    : QWidget(parent)
{
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    m_physicsTimer.setTimerType(Qt::PreciseTimer);
    m_physicsTimer.setInterval(16);
    connect(&m_physicsTimer, &QTimer::timeout, this, &SandboxWidget::stepPhysics);

    m_fpsClock.start();
    m_renderClock.start();

    m_physicsTimer.start();
}

void SandboxWidget::setSelectedMaterial(Material m)
{
    m_selected = m;
    emit materialChanged(m);
    update();
}

void SandboxWidget::setBrushRadius(int r)
{
    m_brushRadius = std::clamp(r, 1, 15);
    update();
}

QRectF SandboxWidget::simViewport() const
{
    const double simAspect = static_cast<double>(Simulation::Width) / Simulation::Height;
    const double w = width();
    const double h = height();
    if (w <= 0 || h <= 0)
        return {};

    double vw, vh, vx, vy;
    if (w / h > simAspect) {
        vh = h;
        vw = h * simAspect;
        vx = (w - vw) * 0.5;
        vy = 0;
    } else {
        vw = w;
        vh = w / simAspect;
        vx = 0;
        vy = (h - vh) * 0.5;
    }
    return {vx, vy, vw, vh};
}

QPointF SandboxWidget::gridToScreen(const QPoint& grid) const
{
    const QRectF vp = simViewport();
    if (vp.isEmpty())
        return {};
    const double cellW = vp.width() / Simulation::Width;
    const double cellH = vp.height() / Simulation::Height;
    return {vp.x() + (grid.x() + 0.5) * cellW, vp.y() + (grid.y() + 0.5) * cellH};
}

QPoint SandboxWidget::gridPos(const QPointF& screenPos) const
{
    const QRectF vp = simViewport();
    if (vp.isEmpty() || !vp.contains(screenPos))
        return {-1, -1};

    const int gx = static_cast<int>((screenPos.x() - vp.x()) * Simulation::Width / vp.width());
    const int gy = static_cast<int>((screenPos.y() - vp.y()) * Simulation::Height / vp.height());
    return {
        std::clamp(gx, 0, Simulation::Width - 1),
        std::clamp(gy, 0, Simulation::Height - 1)};
}

void SandboxWidget::applyBrush(const QPoint& grid, bool erase)
{
    if (grid.x() < 0)
        return;
    m_sim.paintBrush(grid.x(), grid.y(), m_brushRadius, m_selected, erase);
    update();
    emit statsChanged();
}

void SandboxWidget::stepPhysics()
{
    m_sim.step();
    ++m_stepsThisSecond;
    if (m_renderClock.elapsed() >= 16) {
        update();
        m_renderClock.restart();
    }

    if (m_fpsClock.elapsed() >= 1000)
        updateFpsCounter();
}

void SandboxWidget::updateFpsCounter()
{
    m_fps = m_stepsThisSecond;
    m_stepsThisSecond = 0;
    m_fpsClock.restart();
    emit statsChanged();
}

void SandboxWidget::drawBrushOutline(QPainter& p) const
{
    const QRectF vp = simViewport();
    const QPointF cursor = mapFromGlobal(QCursor::pos());
    if (!vp.contains(cursor))
        return;

    const QPoint g = gridPos(cursor);
    if (g.x() < 0)
        return;

    const QPointF center = gridToScreen(g);
    const double cell = vp.width() / Simulation::Width;
    const double radiusPx = m_brushRadius * cell;

    QColor outline = materialInfo(m_selected).color.lighter(150);
    outline.setAlpha(220);
    p.setPen(QPen(outline, 2));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(center, radiusPx, radiusPx);
}

void SandboxWidget::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.fillRect(rect(), QColor(12, 12, 18));

    const QRectF vp = simViewport();
    p.setRenderHint(QPainter::SmoothPixmapTransform, false);
    p.drawImage(vp, m_sim.image());

    drawBrushOutline(p);
}

void SandboxWidget::mousePressEvent(QMouseEvent* e)
{
    if (e->button() == Qt::LeftButton) {
        m_painting = true;
        applyBrush(gridPos(e->position()), false);
    } else if (e->button() == Qt::RightButton) {
        m_erasing = true;
        applyBrush(gridPos(e->position()), true);
    }
}

void SandboxWidget::mouseMoveEvent(QMouseEvent* e)
{
    if (m_painting)
        applyBrush(gridPos(e->position()), false);
    else if (m_erasing)
        applyBrush(gridPos(e->position()), true);
    else
        update();
}

void SandboxWidget::mouseReleaseEvent(QMouseEvent* e)
{
    if (e->button() == Qt::LeftButton)
        m_painting = false;
    if (e->button() == Qt::RightButton)
        m_erasing = false;
}

void SandboxWidget::wheelEvent(QWheelEvent* e)
{
    int delta = (e->angleDelta().y() > 0) ? 1 : -1;
    setBrushRadius(m_brushRadius + delta);
    emit statsChanged();
    e->accept();
}
