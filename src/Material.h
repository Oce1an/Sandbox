#pragma once

#include <QColor>
#include <QString>
#include <array>

enum class Material : uint8_t {
    Empty = 0,
    Stone,
    Wood,
    Ice,
    Sand,
    Gunpowder,
    Water,
    Lava,
    Fire,
    Smoke,
    Steam,
    Spark,
    Count
};

enum class MatterKind : uint8_t {
    Empty,
    Solid,
    Powder,
    Liquid,
    Gas,
};

struct MaterialInfo {
    QString name;
    QColor color;
    MatterKind kind;
    bool flammable;
    uint8_t density;
};

inline const MaterialInfo& materialInfo(Material m)
{
    static const std::array<MaterialInfo, static_cast<size_t>(Material::Count)> table = {{
        {QString(), QColor(0, 0, 0, 0), MatterKind::Empty, false, 255},
        {QStringLiteral("Камень"), QColor(100, 100, 110), MatterKind::Solid, false, 255},
        {QStringLiteral("Дерево"), QColor(139, 90, 43), MatterKind::Solid, true, 255},
        {QStringLiteral("Лёд"), QColor(180, 220, 255), MatterKind::Solid, false, 255},
        {QStringLiteral("Песок"), QColor(220, 190, 100), MatterKind::Powder, false, 255},
        {QStringLiteral("Порох"), QColor(60, 60, 60), MatterKind::Powder, true,  255},
        {QStringLiteral("Вода"), QColor(40, 120, 220), MatterKind::Liquid, false, 127},
        {QStringLiteral("Лава"), QColor(255, 80, 20), MatterKind::Liquid, false, 129},
        {QStringLiteral("Огонь"), QColor(255, 140, 30), MatterKind::Gas, true, 0},
        {QStringLiteral("Дым"), QColor(80, 80, 80, 180), MatterKind::Gas, false, 100},
        {QStringLiteral("Пар"), QColor(200, 200, 220, 160), MatterKind::Gas, false, 99},
    }};
    return table[static_cast<size_t>(m)];
}

inline bool isEmpty(Material m) { return m == Material::Empty; }
inline bool isSolid(Material m) { return materialInfo(m).kind == MatterKind::Solid; }
inline bool isPowder(Material m) { return materialInfo(m).kind == MatterKind::Powder; }
inline bool isLiquid(Material m) { return materialInfo(m).kind == MatterKind::Liquid; }
inline bool isGas(Material m) { return materialInfo(m).kind == MatterKind::Gas; }
inline bool isFluid(Material m) { return isLiquid(m) || isGas(m); }

inline constexpr Material kPalette[] = {
    Material::Stone,
    Material::Wood,
    Material::Ice,
    Material::Sand,
    Material::Gunpowder,
    Material::Water,
    Material::Lava,
    Material::Fire,
    Material::Steam,
};
inline constexpr int kPaletteSize = sizeof(kPalette) / sizeof(kPalette[0]);