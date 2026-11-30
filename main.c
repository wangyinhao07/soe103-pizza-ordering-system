/*
 * File Name   : main.c
 * Module      : Program entry and top-level menus
 * Author      : En (Member A, team leader)
 * Description : Starts the program, loads data, shows the main menu,
 *               and sends the user to the manager menu or the customer
 *               menu. On Exit, or when input ends, it saves and frees memory.
 *               Other members' screens are called from here. Several of
 *               them still print [TODO] until that member finishes them.
 * Version     : 1.0  2026-11-10
 *
 * Program outline
 *   1. Create one ShopData object on the heap. It is about 2 MB, which
 *      is too large to put on the stack.
 *   2. Ask fileio to load the data files. Missing pieces use defaults.
 *   3. If the customer list is still empty (Member E's loader is a stub),
 *      read data/customers.txt here so login can be demonstrated.
 *   4. Repeat the main menu until the user chooses Exit, or until
 *      Ctrl+D / Ctrl+Z ends the input.
 *   5. Save, free the memory, and say goodbye.
 *
 * There are no global variables. Every module receives the ShopData pointer.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

#include "common.h"
#include "utils.h"
#include "fileio.h"
#include "auth.h"
#include "menu.h"
#include "customer.h"
#include "order.h"
#include "stats.h"

/* Prototypes for the functions in this file. main() is the story;
 * the helpers below it do one job each. */
static void manager_menu(ShopData *shop);
static void customer_menu(ShopData *shop, int custIndex);
static int input_ended(void);

/*
 * Function : input_ended
 * Purpose  : True after a read has already hit end of input.
 *            feof stays true, so the menus can stop without asking again.
 */
static int input_ended(void)
{
    return feof(stdin) || ferror(stdin);
}

/*
 * Function : manager_menu
 * Purpose  : Options shown after a successful manager login.
 *            0 logs out and returns to the main menu. Nothing is deleted.
 */
static void manager_menu(ShopData *shop)
{
    int choice;
    int rc;
    int pwdRc;

    if (shop == NULL) {
        return;
    }

    for (;;) {
        printf("\n===== Shop Manager =====\n");
        printf("1. Edit pizza menu and prices\n");
        printf("2. Manage customers\n");
        printf("3. Sales statistics\n");
        printf("4. Change manager password\n");
        printf("0. Log out\n");

        rc = read_int("Choice: ", 0, 4, &choice);
        if (rc != ST_OK) {
            /* End of input, or a programmer error in the range. Stop. */
            return;
        }
        if (choice == 0) {
            printf("Logged out.\n");
            return;
        }

        switch (choice) {
        case 1:
            menu_manage_ui(shop);              /* Member B */
            break;
        case 2:
            customer_manage_ui(shop);          /* Member C */
            break;
        case 3:
            stats_report_ui(shop);             /* Member E */
            break;
        case 4:
            pwdRc = change_manager_password_ui(shop);  /* Member A */
            if (pwdRc == ST_CANCEL) {
                printf("Password change cancelled.\n");
            } else if (pwdRc != ST_OK && pwdRc != ST_EOF) {
                printf("Password was not changed.\n");
            }
            break;
        default:
            /* read_int already limits the range. This is a safety net. */
            break;
        }

        /* Sub-screens print their result and return. Pause so the
         * user can read it before the menu is drawn again. */
        if (!input_ended()) {
            pause_for_enter();
        }
        if (input_ended()) {
            return;
        }
    }
}

/*
 * Function : customer_menu
 * Purpose  : Options shown after a successful customer login.
 * Params   : custIndex - index into shop->customers, not the account number
 */
static void customer_menu(ShopData *shop, int custIndex)
{
    int choice;
    int rc;
    Customer *cust;

    if (shop == NULL || custIndex < 0 || custIndex >= shop->customerCount) {
        printf("  ! Customer session is invalid.\n");
        return;
    }

    for (;;) {
        cust = &shop->customers[custIndex];
        printf("\n===== Customer: %s =====\n", cust->name);
        customer_print(cust);
        printf("1. Place an order\n");
        printf("2. Order history\n");
        printf("3. Deposit money\n");
        printf("4. Edit my phone / password\n");
        printf("0. Log out\n");

        rc = read_int("Choice: ", 0, 4, &choice);
        if (rc != ST_OK) {
            return;
        }
        if (choice == 0) {
            printf("Logged out.\n");
            return;
        }

        switch (choice) {
        case 1:
            order_place_ui(shop, custIndex);             /* Member D */
            break;
        case 2:
            order_history_ui(shop, cust->accountNo);     /* Member D */
            break;
        case 3:
            customer_deposit_ui(shop, custIndex);        /* Member C */
            break;
        case 4:
            customer_edit_self_ui(shop, custIndex);      /* Member C */
            break;
        default:
            break;
        }

        if (!input_ended()) {
            pause_for_enter();
        }
        if (input_ended()) {
            return;
        }
    }
}

/* --------------------------------------------------------------------- */
/* Temporary customer loader                                              */
/*                                                                        */
/* Member E owns fileio.c. Today load_customers() is still a stub, so    */
/* the list is empty and nobody can log in. The functions below read     */
/* data/customers.txt (design draft section 3.4).                         */
/*                                                                        */
/* They do nothing once load_customers() fills shop->customerCount.      */
/* Delete ensure_customers_loaded() and its helpers at that point.       */
/* --------------------------------------------------------------------- */


/*
 * Function : main
 * Purpose  : Program entry. Load, menu loop, save, free.
 */
int main(void)
{
    ShopData *shop;
    int choice;
    int rc;
    int custIndex;
    int running;

    printf("===== Pizza Ordering System =====\n");
    printf("Loading data...\n");

    /* calloc zeroes the memory, so counts start at 0 and strings start empty. */
    shop = (ShopData *)calloc(1, sizeof *shop);
    if (shop == NULL) {
        printf("Fatal: not enough memory to start.\n");
        return EXIT_FAILURE;
    }

    /* Member E: loads files, or leaves the defaults when a file is missing.
     * The menu and the manager account already have working defaults. */
    if (load_all_data(shop) != ST_OK) {
        printf("Warning: could not load every data file. "
               "Continuing with defaults.\n");
    }

    running = 1;
    while (running) {
        if (input_ended()) {
            break;
        }

        printf("\n===== Pizza Ordering System =====\n");
        printf("1. View menu\n");
        printf("2. Customer login\n");
        printf("3. Register a new account\n");
        printf("4. Shop manager login\n");
        printf("0. Exit\n");
        printf("Tip: enter 0 to go back or log out.\n");

        rc = read_int("Choice: ", 0, 4, &choice);
        if (rc != ST_OK) {
            /* Ctrl+D / Ctrl+Z. Fall out of the loop and save. */
            break;
        }

        switch (choice) {
        case 0:
            running = 0;
            break;
        case 1:
            menu_display(&shop->menu, 0); /* 0 = hide options that are off */
            if (!input_ended()) {
                pause_for_enter();
            }
            break;
        case 2:
            custIndex = customer_login_ui(shop);
            if (custIndex >= 0) {
                customer_menu(shop, custIndex);
            }
            /* A negative result is "failed", "cancelled", or end of input.
             * Index 0 would be the first customer, and that is success. */
            break;
        case 3:
            customer_register_ui(shop); /* Member C */
            if (!input_ended()) {
                pause_for_enter();
            }
            break;
        case 4:
            if (manager_login_ui(shop) == ST_OK) {
                manager_menu(shop);
            }
            break;
        default:
            break;
        }
    }

    printf("\nSaving data...\n");
    if (save_all_data(shop) != ST_OK) {
        printf("Warning: some data could not be saved.\n");
    }
    free(shop);
    printf("Goodbye!\n");
    return EXIT_SUCCESS;
}
