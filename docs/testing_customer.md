# C 模块测试记录（customer.c）

> 负责人：Fanxiang.Meng 2576959　对应报告：**Testing 汇总** 中的 customer 部分
> 最后更新：2026-11-23

## 1. 怎么跑

```bash
make test                     # Linux / macOS / MinGW，依次跑 test_utils、test_auth、test_customer
```

Windows 下也可以双击 `build.bat`，然后在本目录运行 `test_customer.exe`（须在项目根目录运行，测试会在 `tests/tmp_stdin.txt` 里写脚本输入）。

测试环境：

| 项目 | 值 |
|---|---|
| 编译器 | gcc (MinGW-w64) / `-Wall -Wextra -std=c99 -pedantic` |
| 结果 | **51 个用例、116 条断言全部通过，0 条失败**，编译零警告 |

单元测试不读数据文件：`tests/test_customer.c` 在内存里按设计文档 6.5 节建了 3 个账号（Alice / Bob / Carol，其中 Carol 已删除），再用 `feed_stdin()` 把键盘输入写进临时文件并重定向到 stdin，所以不需要人手敲。

## 2. 测试账号表（作业要求，与 `data/customers.txt` 保持一致）

| 角色 | 账号 / 用户名 | 密码 | 初始余额 | 用途 |
|---|---|---|---|---|
| Shop Manager | `admin` | `admin123` | — | 店长全部功能（含"顾客管理"） |
| Customer | `100001`（Alice Zhang） | `alice123` | 200.00 | 正常登录、改电话/密码、充值、下单 |
| Customer | `100002`（Bob Li） | `bob12345` | 5.00 | 余额不足、被店长删除后不能登录 |
| Customer | `100003`（Carol Wang） | `carol123` | 0.00 | **已删除账户**，应无法登录 |

新注册的顾客从 `100004` 开始自动分配，删除后号码也不复用。

## 3. 单元测试用例表

`tests/test_customer.c` 里的 `T-CU-xx` 与下表一一对应，`CHECK()` 全部通过。

| Test ID | 模块 | 测试描述 | 输入 | 预期结果 | 实际结果 | 通过 |
|---|---|---|---|---|---|---|
| T-CU-01 | customer | 按账号查有效顾客 | `100001` | 返回下标 0 | 0 | ✓ |
| T-CU-02 | customer | 已删除账户查不到 | `100003`、`999999` | `ST_ERR_NOTFOUND` | 同左 | ✓ |
| T-CU-03 | customer | 姓名/电话/密码非法 | `bad\|name`、`""`、`123`、`abc`、`abc` | `ST_ERR_INPUT` | 同左 | ✓ |
| T-CU-04 | customer | 电话重复 | `13800000001` | `ST_ERR_DUP` | 同左 | ✓ |
| T-CU-05 | customer | 新建账户的初值 | 新顾客 | 账号 100004、余额 0、active=1、有创建时间 | 同左 | ✓ |
| T-CU-06 | customer | 账号连续递增 | 连建 3 个 | 100004 → 100005 → 100006 | 同左 | ✓ |
| T-CU-07 | customer | 容量上限 500 | 第 501 个 | `ST_ERR_FULL`，不越界写数组 | 同左 | ✓ |
| T-CU-08 | customer | 只改姓名（电话传 NULL） | `Alice Wong`, NULL | 姓名变、电话不变 | 同左 | ✓ |
| T-CU-09 | customer | 只改电话（姓名传 NULL） | NULL, `13900000001` | 电话变、姓名不变 | 同左 | ✓ |
| T-CU-10 | customer | 改成别人的电话 | `13800000002` | `ST_ERR_DUP`，原值不变 | 同左 | ✓ |
| T-CU-11 | customer | 非法输入不产生"半更新" | 姓名非法 + 电话合法 | `ST_ERR_INPUT`，两项都不变 | 同左 | ✓ |
| T-CU-12 | customer | 不存在 / 已删除账户 | `999999`、`100003` | `ST_ERR_NOTFOUND` | 同左 | ✓ |
| T-CU-13 | customer | 设置合法密码 | `newpass1` | `ST_OK` 且已写入 | 同左 | ✓ |
| T-CU-14 | customer | 密码格式校验 | `abc`、含空格、NULL | `ST_ERR_INPUT`，原密码不变 | 同左 | ✓ |
| T-CU-15 | customer | 给已删除/不存在账户改密码 | `100003`、`999999` | `ST_ERR_NOTFOUND` | 同左 | ✓ |
| T-CU-16 | customer | 软删除 | 删除 `100001` | active=0、查不到、记录和余额仍保留 | 同左 | ✓ |
| T-CU-17 | customer | 重复删除 / 删不存在账户 | `100001` 两次、`999999` | `ST_ERR_NOTFOUND`，NULL 店铺返回 `ST_ERR_INPUT` | 同左 | ✓ |
| T-CU-18 | customer | **充值边界**（设计文档 2.4） | 0.99 / 1.00 / 5000.00 / 5000.01 | 拒绝 / 接受 / 接受 / 拒绝；0 与负数也拒绝 | 同左 | ✓ |
| T-CU-19 | customer | 余额上限 99,999.99 | 差 1.01 时充 1.01、差 1.00 时充 1.00 | 前者拒绝，后者成功；满了再充拒绝 | 同左 | ✓ |
| T-CU-20 | customer | 扣款不足 | 余额 5.00 扣 5.01，再扣 5.00 | 前者 `ST_ERR_BALANCE`，后者成功到 0，负数 `ST_ERR_INPUT` | 同左 | ✓ |
| T-CU-21 | customer | 自助注册正常流程 | 姓名/电话/密码/确认，充值选 n | 返回新账号 100004，写入列表 | 同左 | ✓ |
| T-CU-22 | customer | 注册时输入 0 取消 | `0` | `ST_CANCEL`，不新增 | 同左 | ✓ |
| T-CU-23 | customer | 注册时遇到 EOF | 空输入 | `ST_EOF`，不死循环 | 同左 | ✓ |
| T-CU-24 | customer | 电话格式错误后重输 | `123`、`abc`、再正确 | 前两次提示重输，第三次成功 | 同左 | ✓ |
| T-CU-25 | customer | 电话已存在后重输 | `13800000001`、再换号 | 提示重输，换号后成功 | 同左 | ✓ |
| T-CU-26 | customer | 两次密码不一致后重输 | `secret34` / `secret99` / 再输入 | 提示不一致，重输后成功 | 同左 | ✓ |
| T-CU-27 | customer | 注册后立即充值 | `y` + `10.00` + `y` | 新账户余额 10.00 | 1000 分 | ✓ |
| T-CU-28 | customer | 列表满时注册 | 顾客数 = 500 | `ST_ERR_FULL`，不越界 | 同左 | ✓ |
| T-CU-29 | customer | 充值 10.00 并确认 | `10.00` + `y` | 余额 200.00 → 210.00 | 同左 | ✓ |
| T-CU-30 | customer | 充值输入 0 取消 | `0` | 余额不变 | 同左 | ✓ |
| T-CU-31 | customer | 充值低于下限（T-CU-01 用例） | `0.99` 再 `0` | 提示范围并重输，0 取消，余额不变 | 同左 | ✓ |
| T-CU-32 | customer | 确认时答 n | `10.00` + `n` | 余额不变 | 同左 | ✓ |
| T-CU-33 | customer | 超过余额上限的充值 | 余额 99,998.99 时充 20.00 | 拒绝并提示最多充 1.00；改充 10.00 成功 | 同左 | ✓ |
| T-CU-34 | customer | 已满额账户 | 余额 = 99,999.99 | 直接提示无法再充，不再提问 | 同左 | ✓ |
| T-CU-35 | customer | 非法下标 / 已删除账户充值 | `-1`、`2`（Carol） | 打印提示，余额不变，不崩溃 | 同左 | ✓ |
| T-CU-36 | customer | 顾客改电话 | `1` + `13900000011` | 电话已更新 | 同左 | ✓ |
| T-CU-37 | customer | 改成同一个号码 | 重复输入 | 提示未变化 | 同左 | ✓ |
| T-CU-38 | customer | 改成别人的号码 | `13800000002` | 提示属于其他账户，原号码不变 | 同左 | ✓ |
| T-CU-39 | customer | 顾客改密码（先验旧密码） | `alice123` + 新密码两次 | 密码已更新 | 同左 | ✓ |
| T-CU-40 | customer | 旧密码错 3 次 | `bad1`、`bad2`、`bad3` | 提示次数用完，密码不变 | 同左 | ✓ |
| T-CU-41 | customer | 已删除账户 / 非法下标改资料 | `2`、`-1` | 拒绝，不崩溃 | 同左 | ✓ |
| T-CU-42 | customer | 店长子菜单直接返回 | `0` | 返回，无副作用 | 同左 | ✓ |
| T-CU-43 | customer | 店长子菜单 EOF | 空输入 | 直接返回，不死循环 | 同左 | ✓ |
| T-CU-44 | customer | 店长添加顾客 | 菜单 `2` + 资料 | 新增 100004（Mia Chen） | 同左 | ✓ |
| T-CU-45 | customer | 店长查看列表 | 菜单 `1` + 回车 | 表格输出，返回主菜单 | 同左 | ✓ |
| T-CU-46 | customer | 店长改姓名、电话留空 | `100001` + `Alice Wong` + 空 | 姓名变、电话不变 | 同左 | ✓ |
| T-CU-47 | customer | 店长重置密码 | `100002` + 新密码两次 | 密码已更新 | 同左 | ✓ |
| T-CU-48 | customer | 店长按姓名片段搜索 | `alice` | 匹配 Alice | 同左 | ✓ |
| T-CU-49 | customer | 删除需二次确认 | 先 `n` 再 `y` | 答 n 不删；答 y 后 active=0 | 同左 | ✓ |
| T-CU-50 | customer | 各界面输入不存在的账号 | `999999` | 统一提示，返回菜单 | 同左 | ✓ |
| T-CU-51 | customer | 传 NULL | `NULL` 店铺/顾客 | 不崩溃 | 同左 | ✓ |

## 4. 集成 / 手工测试清单（报告截图用）

在项目根目录运行 `pizza.exe`（或 `pizza`），按下列路径操作并截图：

| 编号 | 操作路径 | 预期结果 |
|---|---|---|
| T-CI-01 | 主菜单 3 → 注册 → 用新账号登录 | 注册后立即能用新账号登录，余额 0.00 |
| T-CI-02 | 登录后 3 → 充值 10.00 → 确认 | 余额增加，重新登录后余额仍在（需 fileio 完成后） |
| T-CI-03 | 登录后 4 → 改电话 → 重新登录用新电话被店长搜到 | 店长"顾客管理 → 搜索"能按新号码找到 |
| T-CI-04 | 登录后 4 → 改密码 → 退出 → 用旧密码登录 | 旧密码失败，新密码成功 |
| T-CI-05 | 店长登录 → 2 → 5 → 删除 100002 → 退出 → 用 100002 登录 | 提示"Invalid account or password"，无法登录 |
| T-CI-06 | 删除有余额的 100001 | 删除前提示余额（线下退款），删除后统计营业额不变 |
| T-CI-07 | 店长 2 → 6 → 输入 `1380000` | 按电话片段列出全部匹配账户 |
| T-CI-08 | 店长 2 → 7 → 输入 100001 | 显示该顾客订单历史（D 模块完成后） |
| T-CI-09 | 任意输入处按 Ctrl+Z / Ctrl+D | 保存并退出，不死循环 |
| T-CI-10 | 姓名里输入 `|`、电话输入字母、金额输入 `1e5` | 均提示重输，不崩溃 |

## 5. 已知问题（不属于本模块，已在群里报告）

| 编号 | 现象 | 原因 | 建议 |
|---|---|---|---|
| BUG-01 | `test_utils` 在 Windows/MinGW 下有 2 条断言失败：`tests/test_utils.c:117`（`format_money(1250, buf, 1)` 后 `buf[0]` 不是 `'\0'`）和 `:258`（`get_current_datetime(tiny, sizeof tiny)` 后 `strlen(tiny) < 8` 不成立） | MinGW 默认把 `snprintf` 映射到 msvcrt 的 `_snprintf`，缓冲区不够时**不补 `'\0'`**，不符合 C99 | 在 `CFLAGS` 加 `-D__USE_MINGW_ANSI_STDIO=1`（已实测：加上后 `test_utils` 141/141 全过），或由 A 在 `utils.c` 里截断时手动补 `'\0'` |
| BUG-02 | 顾客的增删改、充值目前只在内存生效，退出后丢失 | `fileio.c` 的 `save_customers()` 仍是 TODO（E 负责） | `customer.c` 已经按约定在每次修改后调用 `save_customers(shop, CUSTOMER_FILE)`，E 完成后自动生效 |
| BUG-03 | 店长"7. 查看订单历史"目前只打印 `[TODO] order_history_ui` | D 的 `order.c` 尚未实现 | `customer.c` 只调用冻结接口，D 完成后自动生效 |
