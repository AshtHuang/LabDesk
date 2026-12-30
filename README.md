# LabDesk 实验室器材借用系统

LabDesk 09 是一套在 Windows 上离线运行的 C++11 程序。桌面版和命令行版共用库存、借还和存档逻辑，每台器材按编号独立管理。演示使用虚构数据。

## 运行

在 [Releases](https://github.com/AshtHuang/LabDesk/releases) 下载 Windows x64 便携包，完整解压到本地可写文件夹，再打开 `LabDesk.exe`。便携包也包含命令行程序 `lab_loan.exe`。

如需从源码编译，安装带有 `g++` 和 `windres` 的 MinGW-w64。在项目根目录打开 PowerShell，运行以下命令。

```powershell
.\build_gui.bat
.\build.bat
.\LabDesk.exe
```

## 试用一次预约和归还

1. 选择管理员模式，在「本地存档」点击「一键导入示例」。课堂示例从 10:00 开始。日常使用可选择「载入今日示例」，跟随本机时间。
2. 在「器材总览」查询 10:00 至 11:00。S1 和 S2 是同型号示波器，S1 已借出，S2 仍可预约。
3. 用虚构借用人 `StudentC` 预约 S2，在「借还记录」确认领取，再提前归还。重新查询该时段，S2 恢复可借。
4. 在管理员模式保存，关闭程序。重新打开后，在「本地存档」选择同一份存档并读取。

## 借还规则

- 时间段采用 `[开始, 结束)`。只有同一编号、同一天的有效记录才判断重叠。10:00 至 11:00 和 11:00 至 12:00 可以相邻预约。
- 预约成功后，器材会保留对应时段。到开始时间才能领取。领取窗口最长 15 分钟，短预约以结束时间为限。未领取可取消，超时会释放。
- 到期未还标为逾期。该设备归还前暂停新增预约，已有预约保留。
- 管理员可以登记、改名、送修、恢复和停用器材。管理模式用于单机演示，不提供身份认证。

## 命令行与存档

```powershell
.\lab_loan.exe --live
```

输入 1 新增、2 查询、3 预约、4 归还、5 保存、6 读取、7 领取、8 取消、0 退出。归还、领取和取消使用记录号。日期填 `now` 可从当前时间起预约一小时，最晚到当天午夜。`--replay` 用于原型的固定日期回放。

默认档为程序旁的 `lab_state.txt`，命名档位于 `Save_名称` 目录。读档先完整验证，失败时保留当前状态。换电脑前先保存并关闭程序，再复制整个文件夹。避免多个实例同时写入同一份存档。

## 模块

| 文件 | 职责 |
| --- | --- |
| `inventory.h/.cpp` | 器材登记、按编号查找、状态管理、可借筛选与统计 |
| `loan.h/.cpp` | 时间段、冲突判定、预约、领取、取消、归还及逾期 |
| `lab.h`、`lab_loan.cpp` | 协调库存、借还记录和存读档 |
| `storage.h/.cpp`、`archives.h`、`portable.h` | 存档读写、命名档管理与本地路径限制 |
| `desktop.cpp`、`main.cpp` | Windows 桌面入口和命令行入口 |
| `Example/lab_state.txt`、`sample.lab` | 虚构示例数据 |

## 测试

测试需要 Python 3。先关闭正在运行的程序。`test_desktop.bat` 会编译两个入口并运行命令行、库存、时钟和界面测试。只检查命令行时可以单独运行 `.\run_tests.bat`。

```powershell
.\test_desktop.bat
python -E test_archives.py
python -E test_workflow.py
python -E test_pickup.py
g++ -std=c++11 -Wall -Wextra -pedantic -static test_reservation.cpp loan.cpp -o reservation.exe
.\reservation.exe
g++ -std=c++11 -Wall -Wextra -pedantic -static test_lifecycle.cpp lab_loan.cpp inventory.cpp loan.cpp storage.cpp -o lifecycle.exe
.\lifecycle.exe
```

`demo_gui.bat` 会在独立目录中启动演示副本。`present.bat` 可逐步回放命令行中的冲突拒绝、连续保存、重新读档和损坏存档处理。
