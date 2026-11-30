/*
 * File Name   : fileio.c
 * Module      : Data persistence (text files)
 * Author      : Member E
 * Description : '|' separated text files, see design_draft section 3.4.
 */
#include <stdio.h>
#include <string.h>
#include <limits.h>
#include <errno.h>
#include <stdlib.h>
#include <ctype.h>
#ifdef _WIN32
#include <windows.h>
#endif
#include "fileio.h"
#include "utils.h"

/* Helper: copy a default option into a menu array */
static void set_option(MenuOption *o, int id, const char *name, Money price)
{
    o->id = id;
    strncpy(o->name, name, NAME_LEN - 1);
    o->name[NAME_LEN - 1] = '\0';
    o->price = price;
    o->available = 1;
}

void init_default_menu(Menu *menu)
{
    /* Proposed example values (fen). Price = size + crust + topping */
    set_option(&menu->crusts[0], 1, "Hand Tossed", 0);
    set_option(&menu->crusts[1], 2, "Thin and Crispy", 500);
    set_option(&menu->crusts[2], 3, "Stuffed Crust", 1200);
    menu->crustCount = 3;

    set_option(&menu->sizes[0], 1, "10 inch", 3900);
    set_option(&menu->sizes[1], 2, "12 inch", 4900);
    set_option(&menu->sizes[2], 3, "14 inch", 5900);
    set_option(&menu->sizes[3], 4, "16 inch", 6900);
    menu->sizeCount = 4;

    set_option(&menu->toppings[0], 1, "Margherita", 0);
    set_option(&menu->toppings[1], 2, "Hawaiian", 800);
    set_option(&menu->toppings[2], 3, "BBQ Chicken", 1200);
    set_option(&menu->toppings[3], 4, "Supreme", 1500);
    menu->toppingCount = 4;
}

void init_default_manager(Manager *mgr)
{
    strcpy(mgr->username, "admin");
    strcpy(mgr->password, "admin123");
}

int load_menu(Menu *menu, const char *path)
{
    FILE *fp = fopen(path, "r");
    Menu result = {0};
    char line[LINE_LEN], type, name[NAME_LEN];
    int id, available, *count, capacity, i;
    Money price;
    MenuOption *entries;
    if (!fp) return ST_ERR_FILE;
    while (fgets(line, sizeof line, fp)) {
        if (line[0] == '#' || line[0] == '\n') continue;
        if (sscanf(line, "%c|%d|%31[^|]|%ld|%d", &type, &id, name, &price, &available) != 5 ||
            id <= 0 || price < MIN_PRICE || price > MAX_PRICE ||
            (available != 0 && available != 1) || !is_valid_name(name)) goto invalid;
        switch (type) {
        case 'C': entries = result.crusts; count = &result.crustCount; capacity = MAX_CRUSTS; break;
        case 'S': entries = result.sizes; count = &result.sizeCount; capacity = MAX_SIZES; break;
        case 'T': entries = result.toppings; count = &result.toppingCount; capacity = MAX_TOPPINGS; break;
        default: goto invalid;
        }
        if (*count >= capacity) goto invalid;
        for (i = 0; i < *count; i++)
            if (entries[i].id == id) goto invalid;
        set_option(&entries[*count], id, name, price);
        entries[*count].available = available;
        (*count)++;
    }
    if (ferror(fp) || !result.crustCount || !result.sizeCount || !result.toppingCount) goto invalid;
    fclose(fp);
    *menu = result;
    return ST_OK;
invalid:
    fclose(fp);
    return ST_ERR_FILE;
}

/* Replace a data file only after its complete replacement was written. */
static FILE *open_replacement(const char *path, char *temp, size_t size)
{
    int length = snprintf(temp, size, "%s.tmp", path);
    if (length < 0 || (size_t)length >= size) return NULL;
    return fopen(temp, "w");
}

static int finish_replacement(FILE *fp, const char *temp, const char *path)
{
    int failed = ferror(fp);
    if (fclose(fp) != 0) failed = 1;
#ifdef _WIN32
    if (!failed && !MoveFileExA(temp, path, MOVEFILE_REPLACE_EXISTING)) failed = 1;
#else
    if (!failed && rename(temp, path) != 0) failed = 1;
#endif
    if (failed) remove(temp);
    return failed ? ST_ERR_FILE : ST_OK;
}

int save_menu(const Menu *menu, const char *path)
{
    const MenuOption *lists[] = {menu->crusts, menu->sizes, menu->toppings};
    int counts[] = {menu->crustCount, menu->sizeCount, menu->toppingCount};
    char temp[LINE_LEN];
    int type, i;
    FILE *fp = open_replacement(path, temp, sizeof temp);
    if (!fp) return ST_ERR_FILE;
    for (type = 0; type < OPT_TYPE_COUNT; type++) {
        for (i = 0; i < counts[type]; i++) {
            const MenuOption *o = &lists[type][i];
            fprintf(fp, "%c|%d|%s|%ld|%d\n", "CST"[type], o->id, o->name, o->price, o->available);
        }
    }
    return finish_replacement(fp, temp, path);
}

/*
 * Function : split_pipe
 * Purpose  : Split line into fields separated by '|'. The '|' characters
 *            are replaced with '\0', so each fields[i] is its own string.
 *            line must be writable. Returns the field count, or -1 when
 *            there are more fields than maxFields.
 */
static int split_pipe(char *line, char *fields[], int maxFields)
{
    int count;
    char *p;

    if (line == NULL || fields == NULL || maxFields <= 0) {
        return -1;
    }

    fields[0] = line;
    count = 1;
    for (p = line; *p != '\0'; p++) {
        if (*p == FIELD_SEP) {
            if (count >= maxFields) {
                return -1;
            }
            *p = '\0';
            fields[count] = p + 1;
            count++;
        }
    }
    return count;
}

/*
 * Function : read_file_line
 * Purpose  : Like read_line, but from a file. Does not print messages.
 * Returns  : ST_OK, ST_ERR_INPUT (line longer than buf), or ST_EOF.
 */
static int read_file_line(FILE *fp, char *buf, size_t size)
{
    size_t len;
    int ch;

    if (fgets(buf, (int)size, fp) == NULL) {
        buf[0] = '\0';
        return ST_EOF;
    }

    len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n') {
        buf[len - 1] = '\0';
    } else if (!feof(fp)) {
        while ((ch = fgetc(fp)) != '\n' && ch != EOF) {
            /* Drop the rest of a line that did not fit in buf. */
        }
        buf[0] = '\0';
        return ST_ERR_INPUT;
    }

    trim(buf); /* also removes a Windows '\r' left before the newline */
    return ST_OK;
}

/*
 * Function : parse_customer_line
 * Purpose  : Fill one Customer from
 *            accountNo|name|phone|password|balance_fen|active|createdAt
 *            The line is modified by the split. Returns ST_OK or an error.
 *            On error, *out is left untouched.
 */
static int parse_customer_line(char *line, Customer *out)
{
    char *fields[7];
    int fieldCount;
    int i;
    char *end;
    long accountNo;
    long balance;
    long active;
    Customer rec;

    fieldCount = split_pipe(line, fields, 7);
    if (fieldCount != 7) {
        return ST_ERR_INPUT;
    }
    for (i = 0; i < 7; i++) {
        trim(fields[i]);
    }

    errno = 0;
    accountNo = strtol(fields[0], &end, 10);
    if (errno != 0 || end == fields[0] || *end != '\0') {
        return ST_ERR_INPUT;
    }
    if (accountNo < FIRST_ACCOUNT_NO || accountNo > MAX_ACCOUNT_NO) {
        return ST_ERR_INPUT;
    }

    if (!is_valid_name(fields[1]) || !is_valid_phone(fields[2])
        || !is_valid_password(fields[3])) {
        return ST_ERR_INPUT;
    }

    errno = 0;
    balance = strtol(fields[4], &end, 10);
    if (errno != 0 || end == fields[4] || *end != '\0') {
        return ST_ERR_INPUT;
    }
    if (balance < 0 || balance > MAX_BALANCE) {
        return ST_ERR_INPUT;
    }

    errno = 0;
    active = strtol(fields[5], &end, 10);
    if (errno != 0 || end == fields[5] || *end != '\0') {
        return ST_ERR_INPUT;
    }
    if (active != 0 && active != 1) {
        return ST_ERR_INPUT;
    }

    if (fields[6][0] == '\0' || strlen(fields[6]) >= DATETIME_LEN) {
        return ST_ERR_INPUT;
    }

    /* Every check passed, so it is safe to publish the record. */
    rec.accountNo = (int)accountNo;
    snprintf(rec.name, NAME_LEN, "%s", fields[1]);
    snprintf(rec.phone, PHONE_LEN, "%s", fields[2]);
    snprintf(rec.password, PASSWORD_LEN, "%s", fields[3]);
    rec.balance = balance;
    rec.active = (int)active;
    snprintf(rec.createdAt, DATETIME_LEN, "%s", fields[6]);
    *out = rec;
    return ST_OK;
}

/*
 * Function : append_customer_line
 * Purpose  : Parse one data line and append it when the account is new.
 */
static int append_customer_line(ShopData *shop, char *line)
{
    Customer rec;
    int i;

    if (parse_customer_line(line, &rec) != ST_OK) {
        return ST_ERR_INPUT;
    }
    for (i = 0; i < shop->customerCount; i++) {
        if (shop->customers[i].accountNo == rec.accountNo) {
            return ST_ERR_DUP;
        }
    }
    if (shop->customerCount >= MAX_CUSTOMERS) {
        return ST_ERR_FULL;
    }
    shop->customers[shop->customerCount] = rec;
    shop->customerCount++;
    return ST_OK;
}

/*
 * Function : load_customers
 * Purpose  : Read path into shop. Blank lines and lines starting with '#'
 *            are skipped. A bad line is skipped with a warning.
 * Returns  : ST_OK if the file was opened (even when it added nobody),
 *            ST_ERR_FILE if it could not be opened.
 */
int load_customers(ShopData *shop, const char *path)
{
    FILE *fp;
    char line[LINE_LEN];
    int lineNo;
    int rc;

    fp = fopen(path, "r");
    if (fp == NULL) {
        return ST_ERR_FILE;
    }

    lineNo = 0;
    while ((rc = read_file_line(fp, line, sizeof line)) != ST_EOF) {
        lineNo++;
        if (rc == ST_ERR_INPUT) {
            printf("Warning: line %d in %s is too long and was skipped.\n",
                   lineNo, path);
            continue;
        }
        if (line[0] == '\0' || line[0] == '#') {
            continue;
        }

        rc = append_customer_line(shop, line);
        if (rc == ST_OK) {
            continue;
        }
        if (rc == ST_ERR_FULL) {
            printf("Warning: customer list is full. Stopped reading %s.\n",
                   path);
            break;
        }
        if (rc == ST_ERR_DUP) {
            printf("Warning: line %d in %s duplicates an account "
                   "and was skipped.\n", lineNo, path);
        } else {
            printf("Warning: line %d in %s has a bad format "
                   "and was skipped.\n", lineNo, path);
        }
    }

    if (fclose(fp) != 0) {
        printf("Warning: could not close %s after reading.\n", path);
    }
    return ST_OK;
}

/*
 * Function : load_builtin_customers
 * Purpose  : Last-resort copies of the three accounts in the design draft,
 *            used only when data/customers.txt cannot be read.
 *            100003 Carol is inactive and must not be able to log in.
 */
static void load_builtin_customers(ShopData *shop)
{
    static const char *lines[] = {
        "100001|Alice Zhang|13800000001|alice123|20000|1|2026-11-20 10:00",
        "100002|Bob Li|13800000002|bob12345|500|1|2026-11-20 10:05",
        "100003|Carol Wang|13800000003|carol123|0|0|2026-11-20 10:10"
    };
    int count;
    int i;
    char line[LINE_LEN];

    /* Copy each literal into a writable buffer: parsing inserts '\0'. */
    count = (int)(sizeof lines / sizeof lines[0]);
    for (i = 0; i < count; i++) {
        snprintf(line, sizeof line, "%s", lines[i]);
        if (append_customer_line(shop, line) != ST_OK) {
            printf("Warning: built-in demo account %d was not loaded.\n",
                   i + 1);
        }
    }
}

/*
 * Function : update_next_account_no
 * Purpose  : Set the next new account number to (largest loaded number + 1).
 *            Removed accounts count too, so their numbers are never reused.
 *            Member C's customer_add() will read this field.
 */
static void update_next_account_no(ShopData *shop)
{
    int i;
    int nextNo;

    nextNo = FIRST_ACCOUNT_NO;
    for (i = 0; i < shop->customerCount; i++) {
        if (shop->customers[i].accountNo >= nextNo) {
            nextNo = shop->customers[i].accountNo + 1;
        }
    }
    shop->nextAccountNo = nextNo;
}

/*
 * Function : ensure_customers_loaded
 * Purpose  : Fill the customer list when Member E's loader has not done so.
 */
static void ensure_customers_loaded(ShopData *shop)
{
    if (shop->customerCount > 0) {
        /* Real loader already ran. Do not add the demo accounts on top. */
        return;
    }

    if (load_customers(shop, CUSTOMER_FILE) != ST_OK) {
        printf("Warning: could not open %s. Using built-in demo accounts.\n",
               CUSTOMER_FILE);
        load_builtin_customers(shop);
    } else if (shop->customerCount == 0) {
        printf("Warning: %s has no usable accounts. "
               "Using built-in demo accounts.\n", CUSTOMER_FILE);
        load_builtin_customers(shop);
    }

    update_next_account_no(shop);
    printf("Customer accounts ready: %d\n", shop->customerCount);
}

int save_customers(const ShopData *shop, const char *path)
{
    char temp[LINE_LEN];
    int i;
    FILE *fp = open_replacement(path, temp, sizeof temp);
    if (!fp) return ST_ERR_FILE;
    for (i = 0; i < shop->customerCount; i++) {
        const Customer *c = &shop->customers[i];
        fprintf(fp, "%d|%s|%s|%s|%ld|%d|%s\n", c->accountNo, c->name, c->phone,
                c->password, c->balance, c->active, c->createdAt);
    }
    return finish_replacement(fp, temp, path);
}

int load_orders(ShopData *shop, const char *path)
{
    FILE *fp = fopen(path, "r");
    char line[LINE_LEN];
    Order order;
    int i;
    if (!fp) return ST_ERR_FILE;
    shop->orderCount = 0;
    while (fgets(line, sizeof line, fp)) {
        if (line[0] == '#' || line[0] == '\n') continue;
        if (shop->orderCount >= MAX_ORDERS) goto invalid;
        memset(&order, 0, sizeof order);
        if (sscanf(line, "O|%d|%d|%16[^|]|%d|%ld", &order.orderId, &order.accountNo,
                   order.datetime, &order.itemCount, &order.total) != 5 ||
            order.orderId < FIRST_ORDER_ID || order.orderId == INT_MAX ||
            order.itemCount < 1 || order.itemCount > MAX_ITEMS_PER_ORDER) goto invalid;
        {
            Money total = 0;
            for (i = 0; i < order.itemCount; i++) {
                OrderItem *item = &order.items[i];
                if (!fgets(line, sizeof line, fp) ||
                    sscanf(line, "I|%31[^|]|%31[^|]|%31[^|]|%d|%ld", item->crust, item->size,
                           item->topping, &item->quantity, &item->unitPrice) != 5 ||
                    item->quantity < 1 || item->quantity > MAX_QTY_PER_ITEM ||
                    item->unitPrice < 0 || item->unitPrice > 3 * MAX_PRICE) goto invalid;
                total += item->quantity * item->unitPrice;
            }
            if (total != order.total) goto invalid;
        }
        shop->orders[shop->orderCount++] = order;
    }
    if (ferror(fp)) goto invalid;
    fclose(fp);
    return ST_OK;
invalid:
    fclose(fp);
    return ST_ERR_FILE;
}

static void write_order(FILE *fp, const Order *order)
{
    int i;
    fprintf(fp, "O|%d|%d|%s|%d|%ld\n", order->orderId, order->accountNo,
            order->datetime, order->itemCount, order->total);
    for (i = 0; i < order->itemCount; i++) {
        const OrderItem *item = &order->items[i];
        fprintf(fp, "I|%s|%s|%s|%d|%ld\n", item->crust, item->size, item->topping,
                item->quantity, item->unitPrice);
    }
}

int save_orders(const ShopData *shop, const char *path)
{
    char temp[LINE_LEN];
    int i;
    FILE *fp = open_replacement(path, temp, sizeof temp);
    if (!fp) return ST_ERR_FILE;
    for (i = 0; i < shop->orderCount; i++) write_order(fp, &shop->orders[i]);
    return finish_replacement(fp, temp, path);
}

int append_order(const Order *order, const char *path)
{
    FILE *fp = fopen(path, "a");
    int failed;
    if (!fp) return ST_ERR_FILE;
    write_order(fp, order);
    failed = ferror(fp);
    if (fclose(fp) != 0) failed = 1;
    return failed ? ST_ERR_FILE : ST_OK;
}

int load_manager(Manager *mgr, const char *path)
{
    FILE *fp = fopen(path, "r");
    char line[LINE_LEN];
    Manager parsed;
    if (!fp) return ST_ERR_FILE;
    while (fgets(line, sizeof line, fp)) {
        trim(line);
        if (!line[0] || line[0] == '#') continue;
        if (sscanf(line, "%31[^|]|%16[^\n]", parsed.username, parsed.password) == 2 &&
            is_valid_name(parsed.username) && is_valid_password(parsed.password)) {
            fclose(fp);
            *mgr = parsed;
            return ST_OK;
        }
        break;
    }
    fclose(fp);
    return ST_ERR_FILE;
}

int save_manager(const Manager *mgr, const char *path)
{
    char temp[LINE_LEN];
    FILE *fp = open_replacement(path, temp, sizeof temp);
    if (!fp) return ST_ERR_FILE;
    fprintf(fp, "%s|%s\n", mgr->username, mgr->password);
    return finish_replacement(fp, temp, path);
}

int load_all_data(ShopData *shop)
{
    int i;
    int orderStatus;
    if (load_menu(&shop->menu, MENU_FILE) != ST_OK) init_default_menu(&shop->menu);
    if (load_manager(&shop->manager, MANAGER_FILE) != ST_OK) init_default_manager(&shop->manager);
    (void)load_customers(shop, CUSTOMER_FILE);
    ensure_customers_loaded(shop);
    orderStatus = load_orders(shop, ORDER_FILE);
    shop->nextAccountNo = FIRST_ACCOUNT_NO;
    for (i = 0; i < shop->customerCount; i++)
        if (shop->customers[i].accountNo >= shop->nextAccountNo)
            shop->nextAccountNo = shop->customers[i].accountNo + 1;
    shop->nextOrderId = FIRST_ORDER_ID;
    for (i = 0; i < shop->orderCount; i++)
        if (shop->orders[i].orderId >= shop->nextOrderId)
            shop->nextOrderId = shop->orders[i].orderId + 1;
    return orderStatus;
}

int save_all_data(const ShopData *shop)
{
    int rc = ST_OK;
    if (save_menu(&shop->menu, MENU_FILE) != ST_OK) rc = ST_ERR_FILE;
    if (save_manager(&shop->manager, MANAGER_FILE) != ST_OK) rc = ST_ERR_FILE;
    if (save_customers(shop, CUSTOMER_FILE) != ST_OK) rc = ST_ERR_FILE;
    if (save_orders(shop, ORDER_FILE) != ST_OK) rc = ST_ERR_FILE;
    return rc;
}
