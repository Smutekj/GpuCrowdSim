#pragma once

#include <array>
#include <set>

#include "Sprite.h"
#include "Sprites.h"

#include "Menu/Layout.h"
#include "Utils/ArrayOfLists.h"

constexpr int INVENTORY_MAX_ROWS_COUNT = 6;
constexpr int INVENTORY_MAX_COLS_COUNT = 10;
constexpr float ITEM_SIZE = 30.f;
constexpr float ITEM_MARGIN = 0.f;
constexpr float GRID_WIDTH = ITEM_SIZE * INVENTORY_MAX_COLS_COUNT + 2.f * ITEM_MARGIN * (INVENTORY_MAX_COLS_COUNT - 1);
constexpr float GRID_HEIGHT = ITEM_SIZE * INVENTORY_MAX_ROWS_COUNT + 2.f * ITEM_MARGIN * (INVENTORY_MAX_ROWS_COUNT - 1);

using InventoryItemId = int;
constexpr InventoryItemId NULL_ITEM = -1;

using InventoryId = int;
constexpr InventoryId NULL_INVENTORY = -1;
constexpr int MAX_INVENTORY_COUNT = 128;

enum class ItemId
{
    Oxygen = 0,
    IronIngot,
    Coal,
    Water,
    IronOre,
    Storage,
    SolarPanel,
    GasReactor,
    LiquidReactor,
    MetalFactory,
    GasTank,
    LiquidTank,
    Battery,
    Drill,
    LaserDrill,
    Bomb,
    Plating,
    Count,
};

enum ItemTrait : int
{
    EQUIPABLE = 1 << 0,
    USABLE = 1 << 1,
    STACKABLE = 1 << 2,
    STORABLE = 1 << 3,
    SUBSTANCE = 1 << 4,
    DROPABLE = 1 << 5,
};

struct InventoryEntry
{
    ItemTrait traits;

    Sprite icon;
    SpriteDrawable icon2;

    utils::Vector2i size = {1, 1};

    char *name;
    char *description;
};

struct InventoryItem
{
    int id = NULL_ITEM;
    ui::UIElementId ui_id = ui::NULL_ELEMENT;

    int amount = 1;
    float cooldown;
    utils::Vector2i inventory_coord;
    bool is_grabbed = false;

    bool contains(ui::UIElementId query_ui_id) const;
    bool contains(utils::Vector2i inventory_grid_coord) const;
};

struct Inventory
{
    utils::ArrayList<InventoryItem, InventoryItemId, INVENTORY_MAX_COLS_COUNT * INVENTORY_MAX_ROWS_COUNT> items;

    ui::UIElementId window_id;
    ui::UIElementId grid_id;

    std::size_t rows_count = INVENTORY_MAX_ROWS_COUNT;
    std::size_t cols_count = INVENTORY_MAX_COLS_COUNT;

    std::set<ui::UIElementId> ui_ids;

    bool visible = false;

    Vec2 gridDimension() const
    {
        return {ITEM_SIZE * rows_count + 2.f * ITEM_MARGIN * (rows_count - 1),
                ITEM_SIZE * cols_count + 2.f * ITEM_MARGIN * (cols_count - 1)};
    }
};

struct ItemLocationId
{
    InventoryId inventory = NULL_INVENTORY;
    InventoryItemId id_in_inventory = NULL_ITEM;

    bool operator==(const ItemLocationId &other) const
    {
        return other.inventory == inventory && other.id_in_inventory == id_in_inventory;
    }

    bool operator!() const
    {
        return inventory == NULL_INVENTORY || id_in_inventory == NULL_ITEM;
    }
};

InventoryItem *getItem(ItemLocationId location);

extern std::array<InventoryEntry, (int)ItemId::Count> g_inventory_entries;
extern utils::ArrayList<Inventory, InventoryId, MAX_INVENTORY_COUNT> g_inventories;