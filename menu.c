/*
 * File Name   : menu.c
 * Module      : Pizza menu & pricing
 * Author      : Member B
 */
#include <stdio.h>
#include <string.h>
#include <limits.h>
#include "menu.h"
#include "utils.h"
#include "fileio.h"

const char *option_type_name(OptionType type)
{
    switch (type) {
    case OPT_CRUST:   return "Crust";
    case OPT_SIZE:    return "Size";
    case OPT_TOPPING: return "Topping";
    default:          return "Unknown";
    }
}

int menu_option_count(const Menu *menu, OptionType type)
{
    switch (type) {
    case OPT_CRUST:   return menu->crustCount;
    case OPT_SIZE:    return menu->sizeCount;
    case OPT_TOPPING: return menu->toppingCount;
    default:          return 0;
    }
}

const MenuOption *menu_get_option(const Menu *menu, OptionType type, int index)
{
    if (index < 0 || index >= menu_option_count(menu, type)) return NULL;
    switch (type) {
    case OPT_CRUST:   return &menu->crusts[index];
    case OPT_SIZE:    return &menu->sizes[index];
    case OPT_TOPPING: return &menu->toppings[index];
    default:          return NULL;
    }
}

int menu_find_option(const Menu *menu, OptionType type, int id)
{
    int i, n = menu_option_count(menu, type);
    for (i = 0; i < n; i++) {
        if (menu_get_option(menu, type, i)->id == id) return i;
    }
    return ST_ERR_NOTFOUND;
}

/* Keep removed entries as hidden slots so IDs are not reused. */
static MenuOption *options(Menu *menu, OptionType type, int **count, int *capacity)
{
    switch (type) {
    case OPT_CRUST: *count = &menu->crustCount; *capacity = MAX_CRUSTS; return menu->crusts;
    case OPT_SIZE: *count = &menu->sizeCount; *capacity = MAX_SIZES; return menu->sizes;
    case OPT_TOPPING: *count = &menu->toppingCount; *capacity = MAX_TOPPINGS; return menu->toppings;
    default: return NULL;
    }
}

int menu_add_option(Menu *menu, OptionType type, const char *name, Money price)
{
    int *count, capacity, i, maxId = 0;
    MenuOption *list = options(menu, type, &count, &capacity);
    if (!list || !is_valid_name(name) || price < MIN_PRICE || price > MAX_PRICE)
        return ST_ERR_INPUT;
    if (*count >= capacity) return ST_ERR_FULL;
    for (i = 0; i < *count; i++) {
        if (strcmp(list[i].name, name) == 0) return ST_ERR_DUP;
        if (list[i].id > maxId) maxId = list[i].id;
    }
    if (maxId == INT_MAX) return ST_ERR_FULL;
    list[*count].id = maxId + 1;
    snprintf(list[*count].name, NAME_LEN, "%s", name);
    list[*count].price = price;
    list[*count].available = 1;
    (*count)++;
    return maxId + 1;
}

static MenuOption *find_mutable(Menu *menu, OptionType type, int id)
{
    int *count, capacity;
    int index = menu_find_option(menu, type, id);
    MenuOption *list = options(menu, type, &count, &capacity);
    return list && index >= 0 ? &list[index] : NULL;
}

int menu_rename_option(Menu *menu, OptionType type, int id, const char *newName)
{
    int i;
    MenuOption *entry = find_mutable(menu, type, id);
    if (!entry) return ST_ERR_NOTFOUND;
    if (!is_valid_name(newName)) return ST_ERR_INPUT;
    for (i = 0; i < menu_option_count(menu, type); i++) {
        const MenuOption *other = menu_get_option(menu, type, i);
        if (other != entry && strcmp(other->name, newName) == 0) return ST_ERR_DUP;
    }
    snprintf(entry->name, NAME_LEN, "%s", newName);
    return ST_OK;
}

int menu_set_price(Menu *menu, OptionType type, int id, Money price)
{
    MenuOption *entry = find_mutable(menu, type, id);
    if (!entry) return ST_ERR_NOTFOUND;
    if (price < MIN_PRICE || price > MAX_PRICE) return ST_ERR_INPUT;
    entry->price = price;
    return ST_OK;
}

int menu_set_available(Menu *menu, OptionType type, int id, int available)
{
    int i, visible = 0;
    MenuOption *entry = find_mutable(menu, type, id);
    if (!entry) return ST_ERR_NOTFOUND;
    for (i = 0; i < menu_option_count(menu, type); i++)
        visible += menu_get_option(menu, type, i)->available != 0;
    if (!available && entry->available && visible <= 1) return ST_ERR_INPUT;
    entry->available = available != 0;
    return ST_OK;
}

int menu_remove_option(Menu *menu, OptionType type, int id)
{
    return menu_set_available(menu, type, id, 0);
}

Money menu_calc_price(const Menu *menu, int crustId, int sizeId, int toppingId)
{
    int c = menu_find_option(menu, OPT_CRUST, crustId);
    int s = menu_find_option(menu, OPT_SIZE, sizeId);
    int t = menu_find_option(menu, OPT_TOPPING, toppingId);
    if (c < 0 || s < 0 || t < 0) return ST_ERR_NOTFOUND;
    if (!menu->crusts[c].available || !menu->sizes[s].available ||
        !menu->toppings[t].available) return ST_ERR_INPUT;
    return menu->sizes[s].price + menu->crusts[c].price + menu->toppings[t].price;
}

void menu_display(const Menu *menu, int showHidden)
{
    int type, i;
    char money[32];
    for (type = 0; type < OPT_TYPE_COUNT; type++) {
        printf("\n-- %s --\n", option_type_name((OptionType)type));
        for (i = 0; i < menu_option_count(menu, (OptionType)type); i++) {
            const MenuOption *o = menu_get_option(menu, (OptionType)type, i);
            if (!o->available && !showHidden) continue;
            format_money(o->price, money, sizeof money);
            printf("  %2d. %-20s %s%8s%s\n", o->id, o->name,
                   type == OPT_SIZE ? "  " : "+ ", money,
                   o->available ? "" : "  (hidden)");
        }
    }
}

int menu_select_option(const Menu *menu, OptionType type)
{
    int i, id, status;
    char price[32];
    printf("\n%s\n", option_type_name(type));
    for (i = 0; i < menu_option_count(menu, type); i++) {
        const MenuOption *entry = menu_get_option(menu, type, i);
        if (!entry->available) continue;
        format_money(entry->price, price, sizeof price);
        printf("%d. %s (%s)\n", entry->id, entry->name, price);
    }
    status = read_int("Option ID (0 cancels): ", 0, INT_MAX, &id);
    if (status != ST_OK || id == 0) return ST_CANCEL;
    i = menu_find_option(menu, type, id);
    return i >= 0 && menu_get_option(menu, type, i)->available ? id : ST_ERR_INPUT;
}

void menu_manage_ui(ShopData *shop)
{
    int action, category, id = 0, result;
    Money price = 0;
    char name[LINE_LEN];
    Menu updated = shop->menu;
    OptionType type;
    menu_display(&updated, 1);
    puts("\n1. Add  2. Rename  3. Reprice  4. Hide  5. Show  0. Back");
    if (read_int("Action: ", 0, 5, &action) != ST_OK || !action) return;
    if (read_int("Category (1 crust, 2 size, 3 topping): ", 1, 3, &category) != ST_OK) return;
    type = (OptionType)(category - 1);
    if (action != 1 && read_int("Option ID: ", 1, INT_MAX, &id) != ST_OK) return;
    if ((action == 1 || action == 2) && read_line("Name: ", name, sizeof name) != ST_OK) return;
    if ((action == 1 || action == 3) && read_money("Price: ", MIN_PRICE, MAX_PRICE, &price) != ST_OK) return;
    switch (action) {
    case 1: result = menu_add_option(&updated, type, name, price); break;
    case 2: result = menu_rename_option(&updated, type, id, name); break;
    case 3: result = menu_set_price(&updated, type, id, price); break;
    default: result = menu_set_available(&updated, type, id, action == 5); break;
    }
    if (result < 0) puts("Menu entry could not be changed.");
    else if (save_menu(&updated, MENU_FILE) != ST_OK) puts("Could not save menu.");
    else {
        shop->menu = updated;
        puts("Menu saved.");
    }
}
