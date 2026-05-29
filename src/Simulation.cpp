#include "Simulation.h"

#include <QColor>
#include <algorithm>

namespace {

constexpr uint32_t packRgb(const QColor& c)
{
    return static_cast<uint32_t>(qRgb(c.red(), c.green(), c.blue()));
}

constexpr int liquidFlowChance(Material m)
{
    switch (m) {
    case Material::Water:
        return 95;
    case Material::Lava:
        return 75;
    default:
        return 100;
    }
}

constexpr int activeMargin()
{
    return Simulation::ExplosionRadius + 2;
}

}

Simulation::Simulation()
    : m_front(Width * Height, Material::Empty)
    , m_back(Width * Height, Material::Empty)
    , m_exploded(Width * Height, 0)
    , m_moved(Width * Height, 0)
    , m_image(Width, Height, QImage::Format_RGB32)
    , m_dirtyMask(Width * Height, 0)
    , m_rng(std::random_device{}())
    , m_burning(Width * Height, 0)
    , m_burnTimer(Width * Height, 0)
    , m_reverseX(false)
    , m_reverseY(false)
{
    m_colorTable.resize(static_cast<size_t>(Material::Count));
    m_colorTable[static_cast<size_t>(Material::Empty)] = packRgb(QColor(12, 12, 18));
    for (size_t i = 1; i < static_cast<size_t>(Material::Count); ++i)
        m_colorTable[i] = packRgb(materialInfo(static_cast<Material>(i)).color);

    m_image.fill(qRgb(12, 12, 18));
}

void Simulation::clear()
{
    std::fill(m_front.begin(), m_front.end(), Material::Empty);
    std::fill(m_back.begin(), m_back.end(), Material::Empty);
    std::fill(m_exploded.begin(), m_exploded.end(), 0);
    std::fill(m_moved.begin(), m_moved.end(), 0);
    std::fill(m_burning.begin(), m_burning.end(), 0);
    std::fill(m_burnTimer.begin(), m_burnTimer.end(), 0);
    std::fill(m_dirtyMask.begin(), m_dirtyMask.end(), 0);
    m_hasActive = false;
    m_activeBoundsDirty = false;
    m_stepStamp = 1;
    m_image.fill(qRgb(12, 12, 18));
    m_dirty.clear();
}

Material Simulation::at(int x, int y) const
{
    if (!inBounds(x, y))
        return Material::Empty;
    return m_front[index(x, y)];
}

void Simulation::syncPixel(int x, int y, Material m)
{
    auto* line = reinterpret_cast<QRgb*>(m_image.scanLine(y));
    line[x] = static_cast<QRgb>(m_colorTable[static_cast<size_t>(m)]);
}

void Simulation::markDirty(int x, int y)
{
    if (!inBounds(x, y))
        return;
    const int idx = index(x, y);
    if (m_dirtyMask[idx])
        return;
    m_dirtyMask[idx] = 1;
    m_dirty.push_back(idx);
}

void Simulation::flushDirty()
{
    for (int idx : m_dirty) {
        const int x = idx % Width;
        const int y = idx / Width;
        syncPixel(x, y, m_front[idx]);
        m_dirtyMask[idx] = 0;
    }
    m_dirty.clear();
}

void Simulation::includeActiveCell(int x, int y)
{
    if (!inBounds(x, y))
        return;
    if (!m_hasActive) {
        m_hasActive = true;
        m_activeMinX = m_activeMaxX = x;
        m_activeMinY = m_activeMaxY = y;
        return;
    }
    m_activeMinX = std::min(m_activeMinX, x);
    m_activeMinY = std::min(m_activeMinY, y);
    m_activeMaxX = std::max(m_activeMaxX, x);
    m_activeMaxY = std::max(m_activeMaxY, y);
}

void Simulation::rebuildActiveBounds()
{
    m_hasActive = false;
    for (int y = 0; y < Height; ++y) {
        for (int x = 0; x < Width; ++x) {
            if (!isEmpty(m_front[index(x, y)]))
                includeActiveCell(x, y);
        }
    }
    m_activeBoundsDirty = false;
}

void Simulation::rebuildActiveBoundsFromBack(int minX, int minY, int maxX, int maxY)
{
    m_hasActive = false;
    minX = std::clamp(minX, 0, Width - 1);
    minY = std::clamp(minY, 0, Height - 1);
    maxX = std::clamp(maxX, 0, Width - 1);
    maxY = std::clamp(maxY, 0, Height - 1);

    for (int y = minY; y <= maxY; ++y) {
        for (int x = minX; x <= maxX; ++x) {
            if (!isEmpty(m_back[index(x, y)]))
                includeActiveCell(x, y);
        }
    }
    m_activeBoundsDirty = false;
}

void Simulation::copyFrontToBack(int minX, int minY, int maxX, int maxY)
{
    const int width = maxX - minX + 1;
    for (int y = minY; y <= maxY; ++y) {
        const int row = index(minX, y);
        std::copy_n(m_front.begin() + row, width, m_back.begin() + row);
    }
}

void Simulation::copyBackToFront(int minX, int minY, int maxX, int maxY)
{
    const int width = maxX - minX + 1;
    for (int y = minY; y <= maxY; ++y) {
        const int row = index(minX, y);
        std::copy_n(m_back.begin() + row, width, m_front.begin() + row);
    }
}

void Simulation::advanceStepStamp()
{
    ++m_stepStamp;
    if (m_stepStamp != 0)
        return;

    std::fill(m_moved.begin(), m_moved.end(), 0);
    std::fill(m_exploded.begin(), m_exploded.end(), 0);
    m_stepStamp = 1;
}

bool Simulation::wasMoved(int idx) const
{
    return m_moved[idx] == m_stepStamp;
}

void Simulation::markMoved(int idx)
{
    m_moved[idx] = m_stepStamp;
}

bool Simulation::wasExploded(int idx) const
{
    return m_exploded[idx] == m_stepStamp;
}

void Simulation::markExploded(int idx)
{
    m_exploded[idx] = m_stepStamp;
}

void Simulation::setCell(int x, int y, Material m)
{
    if (!inBounds(x, y))
        return;
    int idx = index(x, y);
    const Material old = m_front[idx];
    m_front[idx] = m;
    m_back[idx] = m;
    syncPixel(x, y, m);
    if (!isEmpty(m)) {
        includeActiveCell(x, y);
    } else if (!isEmpty(old)) {
        m_activeBoundsDirty = true;
    }
    if (isEmpty(m)) {
        m_burning[idx] = 0;
        m_burnTimer[idx] = 0;
    }
}

void Simulation::paintBrush(int cx, int cy, int radius, Material m, bool erase)
{
    const int r2 = radius * radius;
    for (int dy = -radius; dy <= radius; ++dy) {
        for (int dx = -radius; dx <= radius; ++dx) {
            if (dx * dx + dy * dy > r2)
                continue;
            const int x = cx + dx;
            const int y = cy + dy;
            if (!inBounds(x, y))
                continue;
            if (erase) {
                setCell(x, y, Material::Empty);
            } else if (m == Material::Fire) {
                if (at(x, y) != Material::Lava)
                    setCell(x, y, m);
            } else if (isEmpty(at(x, y)) || (isPowder(m) && isLiquid(at(x, y)))) {
                setCell(x, y, m);
            }
        }
    }
}

Material Simulation::read(int x, int y) const
{
    return m_front[index(x, y)];
}

Material Simulation::readSafe(int x, int y) const
{
    if (!inBounds(x, y))
        return Material::Empty;
    return m_front[index(x, y)];
}

Material Simulation::readBack(int x, int y) const
{
    if (!inBounds(x, y))
        return Material::Empty;
    return m_back[index(x, y)];
}

void Simulation::commitWrite(int x, int y, Material m, bool allowOverwriteLava)
{
    if (!inBounds(x, y))
        return;
    const int idx = index(x, y);
    const Material existing = m_back[idx];
    if (!allowOverwriteLava && existing == Material::Lava) {
        if (m != Material::Lava && m != Material::Stone)
            return;
    }
    const bool changed = existing != m;
    m_back[idx] = m;
    if (!materialInfo(m).flammable && m != Material::Fire) {
        m_burning[idx] = 0;
        m_burnTimer[idx] = 0;
    }
    if (changed)
        markDirty(x, y);
}

bool Simulation::inBounds(int x, int y) const
{
    return x >= 0 && x < Width && y >= 0 && y < Height;
}

bool Simulation::isPassable(Material target, Material mover, int dy) const
{
    if (isEmpty(target))
        return true;
    if (isSolid(target) || isPowder(target))
        return false;
    if (dy != 0 && isFluid(mover) && isFluid(target)) {
        uint8_t densMover = materialInfo(mover).density;
        uint8_t densTarget = materialInfo(target).density;
        if (dy > 0) { 
            return densMover > densTarget;
        } else if (dy < 0) {
            return densMover < densTarget;
        }
    }
    return false;
}

int Simulation::randomDir()
{
    return (m_rng() & 1) ? -1 : 1;
}

bool Simulation::chance(int percent)
{
    return static_cast<int>(m_rng() % 100) < percent;
}

void Simulation::ignite(int x, int y)
{
    if (!inBounds(x, y))
        return;
    int idx = index(x, y);
    Material m = readBack(x, y);
    if (materialInfo(m).flammable && !m_burning[idx]) {
        m_burning[idx] = 1;
        switch (m) {
            case Material::Wood: m_burnTimer[idx] = 15 + (m_rng() % 10); break;
            case Material::Gunpowder: m_burnTimer[idx] = 2; break;
            default: m_burnTimer[idx] = 8; break;
        }
    }
}

void Simulation::updateBurning(int x, int y)
{
    int idx = index(x, y);
    if (!m_burning[idx])
        return;
    if (m_burnTimer[idx] > 0) {
        m_burnTimer[idx]--;
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                if (readSafe(x + dx, y + dy) == Material::Water) {
                    m_burning[idx] = 0;
                    m_burnTimer[idx] = 0;
                    return;
                }
            }
        }
        if (m_burnTimer[idx] == 0) {
            Material m = readBack(x, y);
            if (m == Material::Gunpowder) {
                explode(x, y, ExplosionRadius);
            } else {
                commitWrite(x, y, Material::Fire);
                if (chance(40))
                    commitWrite(x, y, Material::Smoke, true);
            }
        }
    }
}

bool Simulation::step()
{
    if (m_paused)
        return false;
    if (m_activeBoundsDirty)
        rebuildActiveBounds();
    if (!m_hasActive)
        return false;

    const int minX = std::max(0, m_activeMinX - activeMargin());
    const int minY = std::max(0, m_activeMinY - activeMargin());
    const int maxX = std::min(Width - 1, m_activeMaxX + activeMargin());
    const int maxY = std::min(Height - 1, m_activeMaxY + activeMargin());

    m_dirty.clear();
    m_dirty.reserve(4096);
    advanceStepStamp();
    copyFrontToBack(minX, minY, maxX, maxY);

    m_reverseX = !m_reverseX;
    m_reverseY = !m_reverseY;

    for (int y = minY; y <= maxY; ++y) {
        const int rowY = y;
        for (int x = minX; x <= maxX; ++x) {
            int colX = m_reverseX ? (maxX - (x - minX)) : x;
            Material m = readBack(colX, rowY);
            if (m == Material::Spark) {
                commitWrite(colX, rowY, Material::Fire);
                continue;
            }
            if (m == Material::Smoke || m == Material::Steam)
                updateGas(colX, rowY, m);
            else if (m == Material::Fire)
                updateFire(colX, rowY);
        }
    }

    for (int y = maxY; y >= minY; --y) {
        const int rowY = y;
        for (int x = minX; x <= maxX; ++x) {
            int colX = m_reverseX ? (maxX - (x - minX)) : x;
            const Material m = readBack(colX, rowY);
            if (isPowder(m))
                updatePowder(colX, rowY, m);
            else if (isLiquid(m))
                updateLiquidFall(colX, rowY, m);
        }
    }

    for (int spreadPass = 0; spreadPass < 2; ++spreadPass) {
        for (int y = maxY; y >= minY; --y) {
            const int rowY = y;
            if (m_reverseX) {
                for (int x = maxX; x >= minX; --x) {
                    updateLiquidSpread(x, rowY, spreadPass);
                }
            } else {
                for (int x = minX; x <= maxX; ++x) {
                    updateLiquidSpread(x, rowY, spreadPass);
                }
            }
        }
    }

    for (int y = minY; y <= maxY; ++y) {
        int rowY = m_reverseY ? (maxY - (y - minY)) : y;
        for (int x = minX; x <= maxX; ++x) {
            int colX = m_reverseX ? (maxX - (x - minX)) : x;
            const Material m = readBack(colX, rowY);
            if (isSolid(m))
                updateSolid(colX, rowY, m);
        }
    }

    rebuildActiveBoundsFromBack(minX, minY, maxX, maxY);
    copyBackToFront(minX, minY, maxX, maxY);
    flushDirty();
    return true;
}

void Simulation::tryMove(int x, int y, int nx, int ny)
{
    if (!inBounds(nx, ny))
        return;
    const int fromIdx = index(x, y);
    if (wasMoved(fromIdx))
        return;
    const int toIdx = index(nx, ny);
    if (wasMoved(toIdx))
        return;
    const Material cell = readBack(x, y);
    if (isEmpty(cell))
        return;
    const Material dest = readBack(nx, ny);
    const int dy = ny - y;
    if (!isPassable(dest, cell, dy))
        return;
    const bool lavaMove = cell == Material::Lava;
    commitWrite(x, y, Material::Empty, lavaMove);
    commitWrite(nx, ny, cell, lavaMove);
    if (!isEmpty(dest) && dest != cell)
        commitWrite(x, y, dest, lavaMove);
    markMoved(fromIdx);
    markMoved(toIdx);
}

void Simulation::trySwap(int x, int y, int nx, int ny)
{
    if (!inBounds(nx, ny))
        return;
    const Material a = readBack(x, y);
    const Material b = readBack(nx, ny);
    const int fromIdx = index(x, y);
    const int toIdx = index(nx, ny);
    if (wasMoved(fromIdx) || wasMoved(toIdx))
        return;
    if (isEmpty(a))
        return;
    const int dy = ny - y;
    if (!isPassable(b, a, dy))
        return;
    const bool lavaMove = a == Material::Lava || b == Material::Lava;
    commitWrite(x, y, b, lavaMove);
    commitWrite(nx, ny, a, lavaMove);
    markMoved(fromIdx);
    markMoved(toIdx);
}

void Simulation::tryMeltIce(int iceX, int iceY, int ix, int iy)
{
    if (readBack(iceX, iceY) != Material::Ice)
        return;
    commitWrite(iceX, iceY, Material::Water);
}

void Simulation::updateSolid(int x, int y, Material m)
{
    int idx = index(x, y);
    if (materialInfo(m).flammable) {
        bool nearFire = false;
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                if (readSafe(x + dx, y + dy) == Material::Fire) {
                    nearFire = true;
                    break;
                }
            }
        }
        if (nearFire && !m_burning[idx]) {
            ignite(x, y);
        }
        updateBurning(x, y);
        if (readBack(x, y) != m)
            return;
    }

    if (m == Material::Stone) {
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                if (readSafe(x + dx, y + dy) == Material::Lava && chance(4)) {
                    commitWrite(x, y, Material::Lava);
                    return;
                }
            }
        }
    }

    if (m == Material::Ice) {
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                const Material n = readSafe(x + dx, y + dy);
                if ((n == Material::Fire || n == Material::Lava) && chance(10)) {
                    commitWrite(x, y, Material::Water);
                    return;
                }
            }
        }
    }
}

void Simulation::reactWaterLava(int x, int y, int lx, int ly)
{
    if (inBounds(x, y))
        commitWrite(x, y, Material::Stone, true);
    if (inBounds(lx, ly))
        commitWrite(lx, ly, Material::Stone, true);
}

void Simulation::updatePowder(int x, int y, Material m)
{
    const int idx = index(x, y);
    if (wasMoved(idx) || readBack(x, y) != m)
        return;

    if (m == Material::Gunpowder) {
        if (wasExploded(idx))
            return;
        static const int dx4[] = {0, 1, 0, -1};
        static const int dy4[] = {-1, 0, 1, 0};
        for (int i = 0; i < 4; ++i) {
            const Material n = readSafe(x + dx4[i], y + dy4[i]);
            if (n == Material::Fire) {
                explode(x, y, ExplosionRadius);
                return;
            }
        }
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                if (readSafe(x + dx, y + dy) == Material::Lava) {
                    explode(x, y, ExplosionRadius);
                    return;
                }
            }
        }
    }

    if (y >= Height - 1)
        return;

    const int below = y + 1;
    const Material under = readBack(x, below);

    if (isEmpty(under)) {
        tryMove(x, y, x, below);
        return;
    }
    if (under == Material::Water && (m == Material::Sand || m == Material::Gunpowder)) {
        trySwap(x, y, x, below);
        return;
    }
    if (under == Material::Fire && m == Material::Gunpowder) {
        explode(x, y, ExplosionRadius);
        return;
    }

    const int dir = randomDir();
    const int diagY = y + 1;
    if (inBounds(x + dir, diagY) && isEmpty(readBack(x + dir, diagY))
        && isEmpty(readBack(x + dir, y))) {
        tryMove(x, y, x + dir, diagY);
        return;
    }
    if (inBounds(x - dir, diagY) && isEmpty(readBack(x - dir, diagY))
        && isEmpty(readBack(x - dir, y)))
        tryMove(x, y, x - dir, diagY);
}

void Simulation::updateLiquidFall(int x, int y, Material m)
{
    const int idx = index(x, y);
    if (wasMoved(idx) || readBack(x, y) != m)
        return;

    if (m == Material::Water) {
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                if (dx == 0 && dy == 0) continue;
                const Material n = readSafe(x + dx, y + dy);
                if (n == Material::Fire) {
                    commitWrite(x, y, Material::Steam);
                    return;
                }
                if (n == Material::Lava) {
                    reactWaterLava(x, y, x + dx, y + dy);
                    return;
                }
            }
        }
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                if (dx == 0 && dy == 0) continue;
                if (readSafe(x + dx, y + dy) == Material::Ice && chance(1)) {
                    commitWrite(x, y, Material::Ice);
                    return;
                }
            }
        }
    }

    if (m == Material::Lava) {
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                const Material n = readSafe(x + dx, y + dy);
                if (n == Material::Water) {
                    reactWaterLava(x, y, x + dx, y + dy);
                    return;
                }
                if (n == Material::Ice) {
                    tryMeltIce(x + dx, y + dy, x, y);
                    return;
                }
                if ((n == Material::Wood || n == Material::Gunpowder) && chance(20)) {
                    ignite(x + dx, y + dy);
                }
                if (n == Material::Gunpowder && !wasExploded(index(x + dx, y + dy))) {
                    explode(x + dx, y + dy, ExplosionRadius);
                    return;
                }
            }
        }
    }

    if (!chance(liquidFlowChance(m)))
        return;

    if (y < Height - 1) {
        const int below = y + 1;
        const Material under = readBack(x, below);
        if (isEmpty(under)) {
            tryMove(x, y, x, below);
            return;
        }
        if (isFluid(under)) {
            if (isPassable(under, m, 1)) {
                trySwap(x, y, x, below);
                return;
            }
        }
    }

    int dir = randomDir();
    for (int attempt = 0; attempt < 2; ++attempt) {
        int nx = x + dir;
        int ny = y + 1;
        if (inBounds(nx, ny)) {
            Material target = readBack(nx, ny);
            if (isEmpty(target) || (isFluid(target) && materialInfo(target).density < materialInfo(m).density)) {
                trySwap(x, y, nx, ny);
                return;
            }
        }
        dir = -dir;
    }
}

void Simulation::updateLiquidSpread(int x, int y, int pass)
{
    const int idx = index(x, y);
    if (wasMoved(idx))
        return;
    Material cell = readBack(x, y);
    if (!isLiquid(cell))
        return;
    if (pass > 0 && cell != Material::Water)
        return;
    if (!chance(liquidFlowChance(cell)))
        return;

    const bool hasPressure =
        (inBounds(x, y - 1) && readBack(x, y - 1) == cell)
        || (inBounds(x - 1, y) && readBack(x - 1, y) == cell)
        || (inBounds(x + 1, y) && readBack(x + 1, y) == cell);

    const bool canLevelSurface =
        cell == Material::Water
        && inBounds(x, y - 1)
        && isEmpty(readBack(x, y - 1))
        && inBounds(x, y + 1)
        && readBack(x, y + 1) == Material::Water;

    auto canSinkAt = [this, cell](int tx, int ty) {
        if (!inBounds(tx, ty))
            return false;
        const Material target = readBack(tx, ty);
        return isEmpty(target)
            || (isFluid(target) && materialInfo(target).density < materialInfo(cell).density);
    };

    auto canRestAt = [this, cell](int tx, int ty) {
        if (!inBounds(tx, ty))
            return false;
        const Material target = readBack(tx, ty);
        return isSolid(target) || isPowder(target) || target == cell;
    };

    int dir = m_reverseX ? 1 : -1;
    for (int attempt = 0; attempt < 2; ++attempt) {
        int nx = x + dir;
        if (inBounds(nx, y)) {
            Material target = readBack(nx, y);
            if (isEmpty(target)) {
                if (hasPressure || canSinkAt(nx, y + 1)
                    || (canLevelSurface && canRestAt(nx, y + 1))) {
                    tryMove(x, y, nx, y);
                    return;
                }
            }
            if (isFluid(target) && materialInfo(target).density < materialInfo(cell).density) {
                if (hasPressure || canSinkAt(nx, y + 1)) {
                    trySwap(x, y, nx, y);
                    return;
                }
            }
        }
        dir = -dir;
    }
}

void Simulation::updateGas(int x, int y, Material m)
{
    const int idx = index(x, y);
    if (wasMoved(idx) || readBack(x, y) != m)
        return;

    if (m == Material::Smoke && chance(4)) {
        commitWrite(x, y, Material::Empty);
        return;
    }

    if (m == Material::Steam) {
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                if (readSafe(x + dx, y + dy) == Material::Ice && chance(2)) {
                    commitWrite(x, y, Material::Water);
                    return;
                }
            }
        }
        if (chance(2)) {
            commitWrite(x, y, Material::Empty);
            return;
        }
    }

    if (y <= 0) {
        if (m == Material::Steam && chance(15))
            commitWrite(x, y, Material::Empty);
        return;
    }

    const int above = y - 1;
    if (isEmpty(readBack(x, above))) {
        tryMove(x, y, x, above);
        return;
    }

    const int dir = randomDir();
    if (inBounds(x + dir, above) && isEmpty(readBack(x + dir, above))) {
        tryMove(x, y, x + dir, above);
        return;
    }
    if (inBounds(x - dir, above) && isEmpty(readBack(x - dir, above)))
        tryMove(x, y, x - dir, above);
}

void Simulation::updateFire(int x, int y)
{
    const int idx = index(x, y);
    if (wasMoved(idx) || readBack(x, y) != Material::Fire)
        return;

    if (chance(12)) {
        commitWrite(x, y, Material::Empty);
        return;
    }

    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (dx == 0 && dy == 0)
                continue;
            const int nx = x + dx;
            const int ny = y + dy;
            const Material n = readSafe(nx, ny);
            if (n == Material::Lava)
                continue;
            if (n == Material::Water) {
                commitWrite(x, y, Material::Steam);
                return;
            }
            if (materialInfo(n).flammable) {
                ignite(nx, ny);
            }
            if (n == Material::Gunpowder && !wasExploded(index(nx, ny))) {
                explode(nx, ny, ExplosionRadius);
                commitWrite(x, y, Material::Empty);
                return;
            }
        }
    }

    if (y <= 0)
        return;

    const int above = y - 1;
    if (isEmpty(readBack(x, above)) && chance(55)) {
        tryMove(x, y, x, above);
        return;
    }
    if (chance(25)) {
        const int dir = randomDir();
        const int nx = x + dir;
        if (inBounds(nx, y) && isEmpty(readBack(nx, y)))
            tryMove(x, y, nx, y);
    }
}

void Simulation::explode(int cx, int cy, int radius)
{
    if (!inBounds(cx, cy))
        return;

    const int idx = index(cx, cy);
    if (wasExploded(idx))
        return;
    markExploded(idx);

    const int r2 = radius * radius;
    const int inner2 = (radius / 3) * (radius / 3);
    const int mid2 = (radius * 2 / 3) * (radius * 2 / 3);

    for (int dy = -radius; dy <= radius; ++dy) {
        for (int dx = -radius; dx <= radius; ++dx) {
            const int x = cx + dx;
            const int y = cy + dy;
            if (!inBounds(x, y))
                continue;
            const int dist2 = dx * dx + dy * dy;
            if (dist2 > r2)
                continue;

            const Material old = readBack(x, y);
            if (old == Material::Lava)
                continue;

            if (dist2 < inner2) {
                commitWrite(x, y, Material::Empty);
            } else if (dist2 < mid2) {
                if (chance(20))
                    commitWrite(x, y, Material::Fire);
                else if (chance(15))
                    commitWrite(x, y, Material::Smoke);
                else
                    commitWrite(x, y, Material::Empty);
            } else if (isPowder(old) || old == Material::Stone) {
                commitWrite(x, y, old);
            }
        }
    }
}
