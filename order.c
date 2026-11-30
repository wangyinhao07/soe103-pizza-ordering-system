/*
 * File Name   : order.c
 * Module      : Ordering & order history
 * Author      : Member D
 */
#include <stdio.h>
#include <string.h>
#include <limits.h>
#include "order.h"
#include "menu.h"
#include "utils.h"
#include "fileio.h"
#include "customer.h"

void order_init(Order *order, int accountNo)
{
    memset(order, 0, sizeof *order);
    order->accountNo = accountNo;
}

int order_add_item(Order *order, const Menu *menu, int crustId, int sizeId,
                   int toppingId, int quantity)
{
    Money price = menu_calc_price(menu, crustId, sizeId, toppingId);
    OrderItem *item;
    if (price < 0 || quantity < 1 || quantity > MAX_QTY_PER_ITEM) return ST_ERR_INPUT;
    if (order->itemCount >= MAX_ITEMS_PER_ORDER) return ST_ERR_FULL;
    item = &order->items[order->itemCount];
    strcpy(item->crust, menu_get_option(menu, OPT_CRUST, menu_find_option(menu, OPT_CRUST, crustId))->name);
    strcpy(item->size, menu_get_option(menu, OPT_SIZE, menu_find_option(menu, OPT_SIZE, sizeId))->name);
    strcpy(item->topping, menu_get_option(menu, OPT_TOPPING, menu_find_option(menu, OPT_TOPPING, toppingId))->name);
    item->quantity = quantity;
    item->unitPrice = price;
    order->total = order_calc_total(order) + price * quantity;
    return order->itemCount++;
}

int order_remove_item(Order *order, int itemIndex)
{
    if (itemIndex < 0 || itemIndex >= order->itemCount) return ST_ERR_INPUT;
    order->itemCount--;
    memmove(&order->items[itemIndex], &order->items[itemIndex + 1],
            (size_t)(order->itemCount - itemIndex) * sizeof order->items[0]);
    order->total = order_calc_total(order);
    return ST_OK;
}

Money order_calc_total(const Order *order)
{
    Money total = 0;
    int i;
    for (i = 0; i < order->itemCount; i++) {
        total += order->items[i].unitPrice * order->items[i].quantity;
    }
    return total;
}

int order_checkout(ShopData *shop, Order *order, int custIndex)
{
    Customer *customer;
    Money balance;
    int status;
    if (custIndex < 0 || custIndex >= shop->customerCount || order->itemCount <= 0)
        return ST_ERR_INPUT;
    customer = &shop->customers[custIndex];
    if (!customer->active || order->accountNo != customer->accountNo) return ST_ERR_AUTH;
    if (shop->orderCount >= MAX_ORDERS || shop->nextOrderId == INT_MAX) return ST_ERR_FULL;
    balance = customer->balance;
    order->total = order_calc_total(order);
    status = order->total > 0 ? customer_charge(customer, order->total) : ST_OK;
    if (status != ST_OK) return status;
    order->orderId = shop->nextOrderId;
    get_current_datetime(order->datetime, sizeof order->datetime);
    shop->orders[shop->orderCount++] = *order;
    if (save_customers(shop, CUSTOMER_FILE) != ST_OK) {
        shop->orderCount--;
        customer->balance = balance;
        return ST_ERR_FILE;
    }
    if (save_orders(shop, ORDER_FILE) != ST_OK) {
        shop->orderCount--;
        customer->balance = balance;
        if (save_customers(shop, CUSTOMER_FILE) != ST_OK)
            fputs("Warning: could not restore the balance on disk.\n", stderr);
        return ST_ERR_FILE;
    }
    shop->nextOrderId++;
    return ST_OK;
}

int order_count_for_customer(const ShopData *shop, int accountNo)
{
    int i, n = 0;
    for (i = 0; i < shop->orderCount; i++) {
        if (shop->orders[i].accountNo == accountNo) n++;
    }
    return n;
}

void order_print(const Order *order)
{
    int i;
    char amount[32];
    if (order->orderId > 0) printf("Order #%d | %s\n", order->orderId, order->datetime);
    for (i = 0; i < order->itemCount; i++) {
        const OrderItem *item = &order->items[i];
        format_money(item->unitPrice * item->quantity, amount, sizeof amount);
        printf("%d. %s / %s / %s x%d | %s\n", i + 1, item->crust, item->size,
               item->topping, item->quantity, amount);
    }
    format_money(order->total, amount, sizeof amount);
    printf("Total: %s\n", amount);
}

void order_place_ui(ShopData *shop, int custIndex)
{
    Order cart;
    int action, crust, size, topping, quantity, line, status;
    order_init(&cart, shop->customers[custIndex].accountNo);
    for (;;) {
        order_print(&cart);
        puts("1. Add pizza  2. Remove line  3. Checkout  0. Cancel order");
        if (read_int("Choice: ", 0, 3, &action) != ST_OK || action == 0) return;
        if (action == 1) {
            crust = menu_select_option(&shop->menu, OPT_CRUST);
            if (crust < 0) continue;
            size = menu_select_option(&shop->menu, OPT_SIZE);
            if (size < 0) continue;
            topping = menu_select_option(&shop->menu, OPT_TOPPING);
            if (topping < 0) continue;
            if (read_int("Quantity (0 cancels): ", 0, MAX_QTY_PER_ITEM, &quantity) != ST_OK || !quantity)
                continue;
            if (order_add_item(&cart, &shop->menu, crust, size, topping, quantity) < 0)
                puts("Could not add pizza to the cart.");
        } else if (action == 2) {
            if (cart.itemCount && read_int("Line (0 cancels): ", 0, cart.itemCount, &line) == ST_OK && line)
                order_remove_item(&cart, line - 1);
        } else {
            if (!cart.itemCount) { puts("The cart is empty."); continue; }
            if (read_yes_no("Confirm purchase (y/n): ") != 1) continue;
            status = order_checkout(shop, &cart, custIndex);
            if (status == ST_OK) { order_print(&cart); return; }
            if (status == ST_ERR_BALANCE) puts("Insufficient balance. Edit the cart or return to deposit.");
            else { puts("Could not complete the order."); return; }
        }
    }
}

void order_history_ui(const ShopData *shop, int accountNo)
{
    int i, found = 0;
    for (i = shop->orderCount - 1; i >= 0; i--) {
        if (shop->orders[i].accountNo != accountNo) continue;
        order_print(&shop->orders[i]);
        found = 1;
    }
    if (!found) puts("No orders found.");
}
