#pragma once

#include "Material.h"

#include <QImage>
#include <vector>
#include <random>
#include <cstdint>
#include <cstring>

class Simulation
{
public:
    static constexpr int Width = 1000;
    static constexpr int Height = 500;
    static constexpr int ExplosionRadius = 6;

    Simulation();

    void clear();
    void setPaused(bool paused) { m_paused = paused; }
    bool isPaused() const { return m_paused; }

    bool step();
    void runPhysicsSelfTest();

    Material at(int x, int y) const;
    void setCell(int x, int y, Material m);
    void paintBrush(int cx, int cy, int radius, Material m, bool erase);

    const QImage& image() const { return m_image; }

private:
    int index(int x, int y) const { return y * Width + x; }

    Material read(int x, int y) const;
    Material readBack(int x, int y) const;
    Material readSafe(int x, int y) const;
    void commitWrite(int x, int y, Material m, bool allowOverwriteLava = false);
    void markDirty(int x, int y);
    void flushDirty();
    void syncPixel(int x, int y, Material m);
    void includeActiveCell(int x, int y);
    void rebuildActiveBounds();
    void rebuildActiveBoundsFromBack(int minX, int minY, int maxX, int maxY);
    void copyFrontToBack(int minX, int minY, int maxX, int maxY);
    void copyBackToFront(int minX, int minY, int maxX, int maxY);
    void advanceStepStamp();
    bool wasMoved(int idx) const;
    void markMoved(int idx);
    bool wasExploded(int idx) const;
    void markExploded(int idx);

    bool inBounds(int x, int y) const;
    bool isPassable(Material target, Material mover, int dy) const;

    void updateSolid(int x, int y, Material m);
    void updatePowder(int x, int y, Material m);
    void updateLiquidFall(int x, int y, Material m);
    void updateLiquidSpread(int x, int y, int pass);
    void updateGas(int x, int y, Material m);
    void updateFire(int x, int y);

    void tryMove(int x, int y, int nx, int ny);
    void trySwap(int x, int y, int nx, int ny);
    void explode(int cx, int cy, int radius);
    void reactWaterLava(int x, int y, int lx, int ly);
    void tryMeltIce(int x, int y, int ix, int iy);

    void ignite(int x, int y); 
    void updateBurning(int x, int y);  

    int randomDir();
    bool chance(int percent);

    std::vector<Material> m_front;
    std::vector<Material> m_back;
    std::vector<uint32_t> m_exploded;
    std::vector<uint32_t> m_moved;
    QImage m_image;
    std::vector<uint32_t> m_colorTable;
    std::vector<int> m_dirty;
    std::vector<uint8_t> m_dirtyMask;
    bool m_hasActive = false;
    bool m_activeBoundsDirty = false;
    uint32_t m_stepStamp = 1;
    int m_activeMinX = 0;
    int m_activeMinY = 0;
    int m_activeMaxX = 0;
    int m_activeMaxY = 0;
    bool m_paused = false;
    std::mt19937 m_rng;

    std::vector<uint8_t> m_burning;
    std::vector<int> m_burnTimer;

    bool m_reverseX;
    bool m_reverseY;
};
