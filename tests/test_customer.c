/*
 * File Name   : test_customer.c
 * Module      : Unit tests for customer.c
 * Author      : Fanxiang.Meng 2576959
 * Description : Checks the customer logic functions (unique increasing
 *               account numbers, input validation, duplicate phone, soft
 *               delete, deposit / charge boundaries) and the four screens
 *               with scripted keyboard input. The shop is built in memory,
 *               so no data file is read. The screens save after every
 *               change, so this program is compiled with
 *               -DCUSTOMER_FILE="tests/tmp_customers.txt" and never
 *               touches data/customers.txt.
 *               Run from the project root:  make test
 * Version     : 1.1  2026-12-07
 *
 * Test ids such as T-CU-01 match docs/testing_customer.md and the Testing
 * section of the report.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "customer.h"
#include "utils.h"

static int g_passed = 0;
static int g_failed = 0;

/* Extra parentheses are required when the condition itself contains a comma. */
#define CHECK(cond)                                                         \
    do {                                                                    \
        if (cond) {                                                         \
            g_passed++;                                                     \
        } else {                                                            \
            g_failed++;                                                     \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);         \
        }                                                                   \
    } while (0)

#define TMP_INPUT "tests/tmp_stdin.txt"

/* Pretend the user typed `text`. The next read_* call consumes it. */
static void feed_stdin(const char *text)
{
    FILE *fp;

    fp = fopen(TMP_INPUT, "w");
    if (fp == NULL) {
        printf("FAIL: cannot write %s\n", TMP_INPUT);
        exit(EXIT_FAILURE);
    }
    if (fputs(text, fp) < 0 || fclose(fp) != 0) {
        printf("FAIL: cannot write %s\n", TMP_INPUT);
        exit(EXIT_FAILURE);
    }
    if (freopen(TMP_INPUT, "r", stdin) == NULL) {
        printf("FAIL: cannot reopen stdin\n");
        exit(EXIT_FAILURE);
    }
}

/* The three accounts of the design draft. ShopData is large, so it is
 * allocated on the heap, the same way main() does it. */
static ShopData *make_shop(void)
{
    ShopData *shop;
    Customer *cust;

    shop = (ShopData *)calloc(1, sizeof *shop);
    if (shop == NULL) {
        printf("FAIL: out of memory\n");
        exit(EXIT_FAILURE);
    }

    cust = &shop->customers[0];
    cust->accountNo = 100001;
    snprintf(cust->name, NAME_LEN, "%s", "Alice Zhang");
    snprintf(cust->phone, PHONE_LEN, "%s", "13800000001");
    snprintf(cust->password, PASSWORD_LEN, "%s", "alice123");
    cust->balance = 20000;
    cust->active = 1;
    snprintf(cust->createdAt, DATETIME_LEN, "%s", "2026-11-20 10:00");

    cust = &shop->customers[1];
    cust->accountNo = 100002;
    snprintf(cust->name, NAME_LEN, "%s", "Bob Li");
    snprintf(cust->phone, PHONE_LEN, "%s", "13800000002");
    snprintf(cust->password, PASSWORD_LEN, "%s", "bob12345");
    cust->balance = 500;
    cust->active = 1;
    snprintf(cust->createdAt, DATETIME_LEN, "%s", "2026-11-20 10:05");

    cust = &shop->customers[2];
    cust->accountNo = 100003;
    snprintf(cust->name, NAME_LEN, "%s", "Carol Wang");
    snprintf(cust->phone, PHONE_LEN, "%s", "13800000003");
    snprintf(cust->password, PASSWORD_LEN, "%s", "carol123");
    cust->balance = 0;
    cust->active = 0; /* removed account: must not be found or updated */
    snprintf(cust->createdAt, DATETIME_LEN, "%s", "2026-11-20 10:10");

    shop->customerCount = 3;
    shop->nextAccountNo = 100004;
    return shop;
}

/* ------------------------------------------------------------------ */
/* Logic functions                                                     */
/* ------------------------------------------------------------------ */

static void test_find(void)
{
    ShopData *shop;

    printf("\n-- customer_find --\n");
    shop = make_shop();

    /* T-CU-01 index of an active account. */
    CHECK((customer_find(shop, 100001) == 0));
    CHECK((customer_find(shop, 100002) == 1));
    /* T-CU-02 a removed account is invisible. */
    CHECK((customer_find(shop, 100003) == ST_ERR_NOTFOUND));
    CHECK((customer_find(shop, 999999) == ST_ERR_NOTFOUND));
    CHECK((customer_find(NULL, 100001) == ST_ERR_NOTFOUND));

    free(shop);
}

static void test_add(void)
{
    ShopData *shop;
    int newNo;

    printf("\n-- customer_add --\n");
    shop = make_shop();

    /* T-CU-03 bad name / phone / password are rejected. */
    CHECK((customer_add(NULL, "A", "13800000004", "secret12")
           == ST_ERR_INPUT));
    CHECK((customer_add(shop, NULL, "13800000004", "secret12")
           == ST_ERR_INPUT));
    CHECK((customer_add(shop, "bad|name", "13800000004", "secret12")
           == ST_ERR_INPUT));
    CHECK((customer_add(shop, "", "13800000004", "secret12")
           == ST_ERR_INPUT));
    CHECK((customer_add(shop, "   ", "13800000004", "secret12")
           == ST_ERR_INPUT));
    CHECK((customer_add(shop, "Dave", "123", "secret12") == ST_ERR_INPUT));
    CHECK((customer_add(shop, "Dave", "abcdefghij", "secret12")
           == ST_ERR_INPUT));
    CHECK((customer_add(shop, "Dave", "1380000000a", "secret12")
           == ST_ERR_INPUT));
    CHECK((customer_add(shop, "Dave", "13800000004", "abc") == ST_ERR_INPUT));
    CHECK((customer_add(shop, "Dave", "13800000004", "has space")
           == ST_ERR_INPUT));

    /* T-CU-04 a phone number that an active account already uses. */
    CHECK((customer_add(shop, "Dave", "13800000001", "secret12")
           == ST_ERR_DUP));

    /* T-CU-05 the new account gets the next number, balance 0.00,
     * active, and a creation time. */
    newNo = customer_add(shop, "Dave Kim", "13900000004", "secret12");
    CHECK((newNo == 100004));
    CHECK((shop->customerCount == 4));
    CHECK((shop->nextAccountNo == 100005));
    CHECK((strcmp(shop->customers[3].name, "Dave Kim") == 0));
    CHECK((strcmp(shop->customers[3].phone, "13900000004") == 0));
    CHECK((shop->customers[3].balance == 0));
    CHECK((shop->customers[3].active == 1));
    CHECK((shop->customers[3].createdAt[0] != '\0'));

    /* T-CU-06 numbers keep growing. */
    CHECK((customer_add(shop, "Erin", "13900000005", "secret34") == 100005));

    /* A number that only a removed account used may be reused, because
     * the removed person is no longer reachable under it. */
    CHECK((customer_add(shop, "Frank", "13800000003", "secret56")
           == 100006));

    free(shop);
}

static void test_add_capacity_limit(void)
{
    ShopData *shop;

    printf("\n-- customer_add: capacity --\n");
    shop = make_shop();
    shop->customerCount = MAX_CUSTOMERS;

    /* T-CU-07 the 501st account is refused, not written past the array. */
    CHECK((customer_add(shop, "Dave", "13900000004", "secret12")
           == ST_ERR_FULL));

    free(shop);
}

static void test_never_reuse_number(void)
{
    ShopData *shop;

    printf("\n-- customer numbers are never reused --\n");
    shop = make_shop();

    /* Remove 100002, then add: the new account is 100004, not 100002. */
    CHECK((customer_remove(shop, 100002) == ST_OK));
    CHECK((customer_add(shop, "Dave", "13900000004", "secret12")
           == 100004));

    /* Remove the newest account and add again: 100005, so the removed
     * number 100004 is not handed out twice either. */
    CHECK((customer_remove(shop, 100004) == ST_OK));
    CHECK((customer_add(shop, "Erin", "13900000005", "secret34")
           == 100005));

    free(shop);
}

static void test_update(void)
{
    ShopData *shop;

    printf("\n-- customer_update --\n");
    shop = make_shop();

    /* T-CU-08 change the name only; NULL keeps the phone. */
    CHECK((customer_update(shop, 100001, "Alice Wong", NULL) == ST_OK));
    CHECK((strcmp(shop->customers[0].name, "Alice Wong") == 0));
    CHECK((strcmp(shop->customers[0].phone, "13800000001") == 0));

    /* T-CU-09 change the phone only; NULL keeps the name. */
    CHECK((customer_update(shop, 100001, NULL, "13900000001") == ST_OK));
    CHECK((strcmp(shop->customers[0].name, "Alice Wong") == 0));
    CHECK((strcmp(shop->customers[0].phone, "13900000001") == 0));

    /* T-CU-10 the phone of another active account is refused. */
    CHECK((customer_update(shop, 100001, NULL, "13800000002")
           == ST_ERR_DUP));
    CHECK((strcmp(shop->customers[0].phone, "13900000001") == 0));

    /* T-CU-11 bad text changes nothing at all. */
    CHECK((customer_update(shop, 100001, "bad|name", "13900000002")
           == ST_ERR_INPUT));
    CHECK((strcmp(shop->customers[0].name, "Alice Wong") == 0));
    CHECK((customer_update(shop, 100001, NULL, "12") == ST_ERR_INPUT));

    /* Both NULL is useless but harmless. */
    CHECK((customer_update(shop, 100001, NULL, NULL) == ST_OK));

    /* T-CU-12 unknown and removed accounts. */
    CHECK((customer_update(shop, 999999, "Nobody", NULL)
           == ST_ERR_NOTFOUND));
    CHECK((customer_update(shop, 100003, "Carol", NULL)
           == ST_ERR_NOTFOUND));

    /* Keeping the same phone is allowed (the record skips itself). */
    CHECK((customer_update(shop, 100001, NULL, "13900000001") == ST_OK));

    free(shop);
}

static void test_set_password(void)
{
    ShopData *shop;

    printf("\n-- customer_set_password --\n");
    shop = make_shop();

    /* T-CU-13 a valid password is stored. */
    CHECK((customer_set_password(shop, 100001, "newpass1") == ST_OK));
    CHECK((strcmp(shop->customers[0].password, "newpass1") == 0));

    /* T-CU-14 the format rules still apply. */
    CHECK((customer_set_password(shop, 100001, "abc") == ST_ERR_INPUT));
    CHECK((customer_set_password(shop, 100001, "with space")
           == ST_ERR_INPUT));
    CHECK((customer_set_password(shop, 100001, NULL) == ST_ERR_INPUT));
    CHECK((strcmp(shop->customers[0].password, "newpass1") == 0));

    /* T-CU-15 removed and unknown accounts. */
    CHECK((customer_set_password(shop, 100003, "newpass1")
           == ST_ERR_NOTFOUND));
    CHECK((customer_set_password(shop, 999999, "newpass1")
           == ST_ERR_NOTFOUND));

    free(shop);
}

static void test_remove(void)
{
    ShopData *shop;

    printf("\n-- customer_remove --\n");
    shop = make_shop();

    /* T-CU-16 a soft delete: gone from the list, still in the array. */
    CHECK((customer_remove(shop, 100001) == ST_OK));
    CHECK((shop->customers[0].active == 0));
    CHECK((customer_find(shop, 100001) == ST_ERR_NOTFOUND));
    CHECK((shop->customerCount == 3));
    CHECK((shop->customers[0].balance == 20000)); /* kept for the refund */

    /* T-CU-17 removing twice, or an unknown account, fails cleanly. */
    CHECK((customer_remove(shop, 100001) == ST_ERR_NOTFOUND));
    CHECK((customer_remove(shop, 999999) == ST_ERR_NOTFOUND));
    CHECK((customer_remove(NULL, 100001) == ST_ERR_INPUT));

    free(shop);
}

static void test_deposit(void)
{
    Customer c;

    printf("\n-- customer_deposit --\n");
    memset(&c, 0, sizeof c);

    /* T-CU-18 the boundaries: 0.99 refused, 1.00 accepted,
     * 5000.00 accepted, 5000.01 refused. */
    CHECK((customer_deposit(&c, 99) == ST_ERR_INPUT));
    CHECK((c.balance == 0));
    CHECK((customer_deposit(&c, MIN_DEPOSIT) == ST_OK));
    CHECK((c.balance == 100));
    CHECK((customer_deposit(&c, MAX_DEPOSIT) == ST_OK));
    CHECK((c.balance == 500100));
    CHECK((customer_deposit(&c, MAX_DEPOSIT + 1) == ST_ERR_INPUT));
    CHECK((customer_deposit(&c, 0) == ST_ERR_INPUT));
    CHECK((customer_deposit(&c, -100) == ST_ERR_INPUT));
    CHECK((customer_deposit(NULL, 100) == ST_ERR_INPUT));

    /* T-CU-19 the balance limit: 99,999.99 is the maximum. */
    c.balance = MAX_BALANCE - 100;
    CHECK((customer_deposit(&c, 101) == ST_ERR_INPUT));
    CHECK((c.balance == MAX_BALANCE - 100));
    CHECK((customer_deposit(&c, 100) == ST_OK));
    CHECK((c.balance == MAX_BALANCE));
    CHECK((customer_deposit(&c, 100) == ST_ERR_INPUT));
}

static void test_charge(void)
{
    Customer c;

    printf("\n-- customer_charge --\n");
    memset(&c, 0, sizeof c);
    c.balance = 500;

    /* T-CU-20 one fen short is refused, the exact amount is accepted. */
    CHECK((customer_charge(&c, 501) == ST_ERR_BALANCE));
    CHECK((c.balance == 500));
    CHECK((customer_charge(&c, 500) == ST_OK));
    CHECK((c.balance == 0));
    CHECK((customer_charge(&c, 1) == ST_ERR_BALANCE));
    CHECK((customer_charge(&c, -1) == ST_ERR_INPUT));
    CHECK((customer_charge(NULL, 1) == ST_ERR_INPUT));
}

/* ------------------------------------------------------------------ */
/* Screens, driven by scripted keyboard input                          */
/* ------------------------------------------------------------------ */

static void test_register_ui(void)
{
    ShopData *shop;

    printf("\n-- customer_register_ui --\n");
    shop = make_shop();

    /* T-CU-21 a normal registration, answering "no" to the deposit offer. */
    feed_stdin("Dave Kim\n13900000004\nsecret12\nsecret12\nn\n");
    CHECK((customer_register_ui(shop) == 100004));
    CHECK((shop->customerCount == 4));
    CHECK((strcmp(shop->customers[3].name, "Dave Kim") == 0));

    /* T-CU-22 typing 0 cancels. */
    feed_stdin("0\n");
    CHECK((customer_register_ui(shop) == ST_CANCEL));
    CHECK((shop->customerCount == 4));

    /* T-CU-23 end of input. */
    feed_stdin("");
    CHECK((customer_register_ui(shop) == ST_EOF));

    /* T-CU-24 bad phone lines are asked again, then it succeeds. */
    feed_stdin("Eve\n123\nabc\n13900000005\nsecret34\nsecret34\nn\n");
    CHECK((customer_register_ui(shop) == 100005));

    /* T-CU-25 a phone number that is already used is asked again. */
    feed_stdin("Eve\n13800000001\n13900000006\nsecret34\nsecret34\nn\n");
    CHECK((customer_register_ui(shop) == 100006));

    /* T-CU-26 a password mismatch is asked again. */
    feed_stdin("Eve\n13900000007\nsecret34\nsecret99\n"
               "secret34\nsecret34\nn\n");
    CHECK((customer_register_ui(shop) == 100007));

    /* T-CU-27 the deposit offer works: 10.00 is added at once. */
    feed_stdin("Frank\n13900000008\nsecret34\nsecret34\ny\n10.00\ny\n");
    CHECK((customer_register_ui(shop) == 100008));
    CHECK((shop->customers[7].balance == 1000));

    /* T-CU-28 a full list is reported, not written past the array. */
    shop->customerCount = MAX_CUSTOMERS;
    feed_stdin("Grace\n13900000009\nsecret56\nsecret56\nn\n");
    CHECK((customer_register_ui(shop) == ST_ERR_FULL));

    free(shop);
}

static void test_deposit_ui(void)
{
    ShopData *shop;

    printf("\n-- customer_deposit_ui --\n");
    shop = make_shop();

    /* T-CU-29 deposit 10.00 and confirm. */
    feed_stdin("10.00\ny\n");
    customer_deposit_ui(shop, 0);
    CHECK((shop->customers[0].balance == 21000));

    /* T-CU-30 typing 0 cancels. */
    feed_stdin("0\n");
    customer_deposit_ui(shop, 0);
    CHECK((shop->customers[0].balance == 21000));

    /* T-CU-31 0.99 is below the minimum; the screen asks again, then
     * 0 cancels. */
    feed_stdin("0.99\n0\n");
    customer_deposit_ui(shop, 0);
    CHECK((shop->customers[0].balance == 21000));

    /* T-CU-32 answering "n" at the confirmation changes nothing. */
    feed_stdin("10.00\nn\n");
    customer_deposit_ui(shop, 0);
    CHECK((shop->customers[0].balance == 21000));

    /* T-CU-33 an amount that would pass the limit is refused; a smaller
     * amount is accepted. */
    shop->customers[0].balance = MAX_BALANCE - 1000;
    feed_stdin("20.00\n10.00\ny\n");
    customer_deposit_ui(shop, 0);
    CHECK((shop->customers[0].balance == MAX_BALANCE));

    /* T-CU-34 an account already at the limit needs no answer at all. */
    feed_stdin("");
    customer_deposit_ui(shop, 0);
    CHECK((shop->customers[0].balance == MAX_BALANCE));

    /* T-CU-35 a removed account and an invalid index are refused. */
    feed_stdin("10.00\ny\n");
    customer_deposit_ui(shop, 2);
    CHECK((shop->customers[2].balance == 0));
    customer_deposit_ui(shop, -1);
    customer_deposit_ui(shop, MAX_CUSTOMERS);
    customer_deposit_ui(NULL, 0);

    free(shop);
}

static void test_edit_self_ui(void)
{
    ShopData *shop;

    printf("\n-- customer_edit_self_ui --\n");
    shop = make_shop();

    /* T-CU-36 change the phone number, then leave the submenu. */
    feed_stdin("1\n13900000011\n0\n");
    customer_edit_self_ui(shop, 0);
    CHECK((strcmp(shop->customers[0].phone, "13900000011") == 0));

    /* T-CU-37 typing the same number again changes nothing. */
    feed_stdin("1\n13900000011\n0\n");
    customer_edit_self_ui(shop, 0);
    CHECK((strcmp(shop->customers[0].phone, "13900000011") == 0));

    /* T-CU-38 a phone number of another account is refused. */
    feed_stdin("1\n13800000002\n0\n");
    customer_edit_self_ui(shop, 0);
    CHECK((strcmp(shop->customers[0].phone, "13900000011") == 0));

    /* T-CU-39 change the password (old password first). */
    feed_stdin("2\nalice123\nnewpass9\nnewpass9\n0\n");
    customer_edit_self_ui(shop, 0);
    CHECK((strcmp(shop->customers[0].password, "newpass9") == 0));

    /* T-CU-40 three wrong current passwords stop the change. */
    feed_stdin("2\nbad1\nbad2\nbad3\n0\n");
    customer_edit_self_ui(shop, 0);
    CHECK((strcmp(shop->customers[0].password, "newpass9") == 0));

    /* T-CU-41 a removed account and an invalid index are refused. */
    feed_stdin("1\n13900000012\n0\n");
    customer_edit_self_ui(shop, 2);
    CHECK((strcmp(shop->customers[2].phone, "13800000003") == 0));
    customer_edit_self_ui(shop, -1);
    customer_edit_self_ui(NULL, 0);

    free(shop);
}

static void test_manage_ui(void)
{
    ShopData *shop;

    printf("\n-- customer_manage_ui --\n");
    shop = make_shop();

    /* T-CU-42 leave at once. */
    feed_stdin("0\n");
    customer_manage_ui(shop);

    /* T-CU-43 end of input leaves without a loop. */
    feed_stdin("");
    customer_manage_ui(shop);

    /* T-CU-44 add a customer from the manager menu. */
    feed_stdin("2\nMia Chen\n13900000013\nsecret56\nsecret56\n0\n");
    customer_manage_ui(shop);
    CHECK((shop->customerCount == 4));
    CHECK((strcmp(shop->customers[3].name, "Mia Chen") == 0));

    /* T-CU-45 the list screen, then back. The bare line is the
     * "press Enter" of the pause after the list. */
    feed_stdin("1\n\n0\n");
    customer_manage_ui(shop);

    /* T-CU-46 edit a name and keep the phone. */
    feed_stdin("3\n100001\nAlice Wong\n\n0\n");
    customer_manage_ui(shop);
    CHECK((strcmp(shop->customers[0].name, "Alice Wong") == 0));
    CHECK((strcmp(shop->customers[0].phone, "13800000001") == 0));

    /* T-CU-47 reset a password. */
    feed_stdin("4\n100002\nnewpass9\nnewpass9\n0\n");
    customer_manage_ui(shop);
    CHECK((strcmp(shop->customers[1].password, "newpass9") == 0));

    /* T-CU-48 search by part of a name. */
    feed_stdin("6\n2\nalice\n\n0\n");
    customer_manage_ui(shop);

    /* T-CU-49 remove a customer only after the confirmation. */
    feed_stdin("5\n100002\nn\n0\n");
    customer_manage_ui(shop);
    CHECK((shop->customers[1].active == 1));
    feed_stdin("5\n100002\ny\n0\n");
    customer_manage_ui(shop);
    CHECK((shop->customers[1].active == 0));

    /* T-CU-50 an unknown account in every screen is reported cleanly. */
    feed_stdin("3\n999999\n4\n999999\n5\n999999\n7\n999999\n0\n");
    customer_manage_ui(shop);

    /* T-CU-51 NULL is harmless. */
    customer_manage_ui(NULL);
    customer_list_all(NULL);
    customer_print(NULL);

    free(shop);
}

int main(void)
{
    printf("===== test_customer =====\n");

    test_find();
    test_add();
    test_add_capacity_limit();
    test_never_reuse_number();
    test_update();
    test_set_password();
    test_remove();
    test_deposit();
    test_charge();
    test_register_ui();
    test_deposit_ui();
    test_edit_self_ui();
    test_manage_ui();

    printf("\n------------------------------\n");
    printf("%d check(s) passed, %d failed\n", g_passed, g_failed);
    if (g_failed == 0) {
        printf("ALL CUSTOMER TESTS PASSED\n");
        return EXIT_SUCCESS;
    }
    printf("SOME CUSTOMER TESTS FAILED\n");
    return EXIT_FAILURE;
}
