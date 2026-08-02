#include "Inventory.h"

std::array<InventoryEntry, (int)ItemId::Count> g_inventory_entries;

utils::ArrayList<Inventory, InventoryId, MAX_INVENTORY_COUNT> g_inventories;

InventoryItem *getItem(ItemLocationId location)
{

    if (location.id_in_inventory == NULL_ITEM || location.inventory == NULL_INVENTORY)
    {
        return nullptr;
    }
    
    return &g_inventories.at(location.inventory).items.at(location.id_in_inventory);
}

bool InventoryItem::contains(ui::UIElementId query_ui_id) const
{
    return ui_id == query_ui_id;
}
bool InventoryItem::contains(utils::Vector2i inventory_grid_coord) const
{
    if (id == NULL_ITEM)
    {
        return false;
    }
    assert(id >= 0 && id < g_inventory_entries.size());
    utils::Vector2i size = g_inventory_entries.at(id).size;

    for (int iy = inventory_coord.y; iy < inventory_coord.y + size.y; ++iy)
    {
        for (int ix = inventory_coord.x; ix < inventory_coord.x + size.x; ++ix)
        {
            if (utils::Vector2i{ix, iy} == inventory_grid_coord)
            {
                return true;
            }
        }
    }
    return false;
}