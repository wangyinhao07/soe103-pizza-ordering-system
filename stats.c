/*
 * File Name   : stats.c
 * Module      : Sales statistics
 * Author      : Member E
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <limits.h>
#include "stats.h"
#include "utils.h"

static Money add_revenue(Money first, Money second)
{
    return first > LONG_MAX - second ? LONG_MAX : first + second;
}

/* Return 1 if datetime "YYYY-MM-DD HH:MM" lies in [from,to] (NULL = open) */
static int in_range(const char *datetime, const char *from, const char *to)
{
    if (from != NULL && strncmp(datetime, from, DATE_LEN - 1) < 0) return 0;
    if (to != NULL && strncmp(datetime, to, DATE_LEN - 1) > 0) return 0;
    return 1;
}

Money stats_total_revenue(const ShopData *shop, const char *fromDate, const char *toDate)
{
    Money sum = 0;
    int i;
    for (i = 0; i < shop->orderCount; i++) {
        if (in_range(shop->orders[i].datetime, fromDate, toDate))
            sum = add_revenue(sum, shop->orders[i].total);
    }
    return sum;
}

int stats_total_pizzas(const ShopData *shop, const char *fromDate, const char *toDate)
{
    int i, j, total = 0;
    for (i = 0; i < shop->orderCount; i++) {
        const Order *order = &shop->orders[i];
        if (!in_range(order->datetime, fromDate, toDate)) continue;
        for (j = 0; j < order->itemCount; j++) total += order->items[j].quantity;
    }
    return total;
}

int stats_order_count(const ShopData *shop, const char *fromDate, const char *toDate)
{
    int i, count = 0;
    for (i = 0; i < shop->orderCount; i++)
        count += in_range(shop->orders[i].datetime, fromDate, toDate);
    return count;
}

enum { GROUP_COMBO = OPT_TYPE_COUNT, GROUP_DAY };

static int compare_entries(const void *left, const void *right)
{
    const StatEntry *a = left, *b = right;
    if (a->quantity != b->quantity) return a->quantity < b->quantity ? 1 : -1;
    return strcmp(a->name, b->name);
}

/* Aggregate each completed order line by the requested historical label. */
static int summarize(const ShopData *shop, int group, const char *from,
                     const char *to, StatEntry out[], int maxOut)
{
    int i, j, k, count = 0;
    size_t capacity = (size_t)shop->orderCount * MAX_ITEMS_PER_ORDER;
    StatEntry *all;
    if (!capacity || maxOut <= 0) return 0;
    all = calloc(capacity, sizeof *all);
    if (!all) return ST_ERR_FULL;
    for (i = 0; i < shop->orderCount; i++) {
        const Order *order = &shop->orders[i];
        if (!in_range(order->datetime, from, to)) continue;
        for (j = 0; j < order->itemCount; j++) {
            const OrderItem *item = &order->items[j];
            const char *labels[] = {item->crust, item->size, item->topping};
            char label[sizeof all[0].name];
            if (group == GROUP_DAY) snprintf(label, sizeof label, "%.10s", order->datetime);
            else if (group == GROUP_COMBO)
                snprintf(label, sizeof label, "%s / %s / %s", item->crust, item->size, item->topping);
            else snprintf(label, sizeof label, "%s", labels[group]);
            for (k = 0; k < count && strcmp(label, all[k].name) != 0; k++) {}
            if (k == count) {
                strcpy(all[count].name, label);
                count++;
            }
            all[k].quantity += item->quantity;
            all[k].revenue = add_revenue(all[k].revenue, item->quantity * item->unitPrice);
        }
    }
    qsort(all, (size_t)count, sizeof *all, compare_entries);
    if (count > maxOut) count = maxOut;
    memcpy(out, all, (size_t)count * sizeof *out);
    free(all);
    return count;
}

int stats_by_option(const ShopData *shop, OptionType type, StatEntry out[], int maxOut)
{
    if (type < OPT_CRUST || type >= OPT_TYPE_COUNT) return ST_ERR_INPUT;
    return summarize(shop, type, NULL, NULL, out, maxOut);
}

int stats_top_sellers(const ShopData *shop, StatEntry out[], int maxOut)
{
    return summarize(shop, GROUP_COMBO, NULL, NULL, out, maxOut);
}

int stats_by_day(const ShopData *shop, const char *fromDate, const char *toDate,
                 StatEntry out[], int maxOut)
{
    return summarize(shop, GROUP_DAY, fromDate, toDate, out, maxOut);
}

void stats_report_ui(const ShopData *shop)
{
    StatEntry rows[MAX_STAT_ENTRIES];
    char money[32];
    int choice, n, i;
    format_money(stats_total_revenue(shop, NULL, NULL), money, sizeof money);
    printf("Orders: %d | Pizzas: %d | Revenue: %s\n", stats_order_count(shop, NULL, NULL),
           stats_total_pizzas(shop, NULL, NULL), money);
    puts("1. Crust  2. Size  3. Topping  4. Top 5 combinations  5. By date  0. Back");
    if (read_int("Report: ", 0, 5, &choice) != ST_OK || !choice) return;
    if (choice <= 3) n = stats_by_option(shop, (OptionType)(choice - 1), rows, MAX_STAT_ENTRIES);
    else if (choice == 4) n = stats_top_sellers(shop, rows, 5);
    else n = stats_by_day(shop, NULL, NULL, rows, MAX_STAT_ENTRIES);
    if (n <= 0) puts(n == 0 ? "No sales found." : "Could not calculate report.");
    for (i = 0; i < n; i++) {
        format_money(rows[i].revenue, money, sizeof money);
        printf("%s | %d pizzas | %s\n", rows[i].name, rows[i].quantity, money);
    }
}
