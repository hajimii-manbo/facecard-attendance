# 员工考勤管理系统（Qt + STM32/RC522 + SeetaFace6）

一个运行在 Windows / Linux 桌面端的员工考勤与钱包管理系统：管理员登录后，可以进行员工管理、RFID 刷卡考勤、余额充值扣款，以及基于摄像头的人脸识别考勤。硬件侧由 STM32 单片机 + RC522 射频模块完成读卡与钱包读写，PC 端通过串口与单片机通信；人脸部分集成开源人脸库 SeetaFace6，实现本地离线人脸特征提取与 1:N 比对。

A desktop attendance & e-wallet system built with Qt Widgets. It talks to an STM32 + RC522 RFID reader over a serial port for card-based check-in and balance management, and uses SeetaFace6 for offline camera face recognition.

## 功能特性

| 模块 | 说明 |
| --- | --- |
| 登录 / 注册 | 管理员账号校验，支持注册（密码建议自行改为哈希存储，见"已知不足"） |
| 员工管理 | 增删改查、按姓名/工号模糊搜索、分配/解绑 RFID 卡号，头像与人脸特征入库 |
| 考勤打卡 | RFID 刷卡自动打卡、人脸比对自动打卡，防重复打卡（当日唯一签到） |
| 考勤记录 | 按日期区间 / 员工查询打卡记录，导出 CSV（UTF-8 BOM，Excel 直接打开不乱码） |
| 串口调试 | 枚举可用串口、收发指令、原始日志显示，用于硬件联调 |
| 余额管理 | 对卡内钱包充值 / 扣款 / 查询余额（读写扇区数据块） |
| 人脸考勤 | 摄像头实时预览、人脸注册（1:1 录入）、1:N 识别、相似度阈值可调 |

## 系统架构

```
┌──────────────────────── Qt 桌面客户端 ────────────────────────┐
│  MainWindow(登录)  →  ManageWindow(QTabWidget 六个功能页)      │
│        │                    │            │          │        │
│     MySqlite          MySerial      MyCamera    FaceEngine   │
│   (QSQLITE)        (QSerialPort)  (QCamera)   (SeetaFace6)   │
└────────┼─────────────────┼─────────────┼───────────┼────────┘
         │                 │             │           │
    employee.db      UART 115200     USB 摄像头   本地模型文件
                           │         (640x480)   (face_*.csta)
                    ┌──────┴──────┐
                    │   STM32     │
                    │   + RC522   │  ← Mifare 卡 / 钱包扇区
                    └─────────────┘
```

- **界面层**：Qt Widgets，纯代码 + `.ui` 文件混合；`objectName` 约定实现信号槽自动连接。
- **数据层**：SQLite 单文件数据库，Qt SQL 模块访问，全部 SQL 走 `prepare + bindValue` 参数绑定。
- **通信层**：`QSerialPort` 异步读取，`readyRead` 信号驱动分帧解析，按业务状态机路由响应。
- **识别层**：SeetaFace6（检测 → 5 点关键点对齐 → 1024 维特征 → 余弦相似度比对），单例 + 懒加载封装。

## 开发环境

| 依赖 | 版本 | 说明 |
| --- | --- | --- |
| Qt | 5.12.0 | 需要 `core gui widgets sql serialport multimedia multimediawidgets` 模块 |
| 编译器 | MinGW 7.3 64-bit | MSVC 亦可，需自行调整库路径 |
| SeetaFace6 | 预编译版 | 提供 `include/`、`lib/*.dll`、`models/*.csta` |
| 硬件 | STM32F103 + RC522 | 固件需支持 `get/read/write/add/del/init/balance` 指令集 |
| 操作系统 | Windows 10/11 | Linux 下路径与 DLL 名称需调整 |

## 快速开始

```bash
# 1. 克隆仓库
git clone <你的仓库地址>
cd face_demo

# 2. 指定 SeetaFace6 路径（默认 D:/Qt/tools/SeetaFace6）
#    方式一：设置环境变量
set SEETA_ROOT=D:/your/path/SeetaFace6
#    方式二：直接改 FaceDemo.pro 里的 SEETA_ROOT 默认值

# 3. 用 Qt Creator 打开 FaceDemo.pro，选择 Desktop Qt 5.12 MinGW 64-bit Kit
#    先执行一次 "Run qmake"，再 Build / Run
```

命令行构建：

```powershell
qmake FaceDemo.pro
mingw32-make -j4
```

构建成功后 `deploy_seeta.bat` 会由 `QMAKE_POST_LINK` 自动调用，把 SeetaFace6 的 DLL 与模型拷贝到可执行文件目录，直接运行 `FaceDemo.exe` 即可。默认管理员账号：`admin / 123456`（首次运行自动创建）。

## 使用流程

1. **串口调试**页：插入 USB 转串口线 → 刷新串口 → 打开 → 把卡放到读卡器上，日志应显示 `卡号:65-bc-5e-6` 之类的回包。
2. **员工管理**页：新增员工并给"卡号"字段填入上一步读到的卡号（等价于发卡注册）。
3. **考勤打卡**页：勾选"刷卡自动打卡"，刷卡即完成签到；同一张卡当日重复刷会提示已打卡。
4. **余额管理**页：`init` 初始化扇区数据块 → `add / del / balance` 充值、扣款、查询。
5. **人脸考勤**页：先"注册人脸"（对准摄像头，程序自动检测并对齐后写入特征），之后打开摄像头即自动 1:N 识别打卡。

## 串口协议

ASCII 文本指令，以 `\r\n` 结尾，波特率 115200-8-N-1：

| 指令 | 作用 | 示例 |
| --- | --- | --- |
| `get` | 读取当前卡号 | `get` → `卡号:65-bc-5e-6` |
| `init s b` | 初始化扇区 s 块 b 的钱包区 | `init 1 2` |
| `add s b v` | 充值 v 元 | `add 1 2 100` |
| `del s b v` | 扣款 v 元 | `del 1 2 30` |
| `balance s b` | 查询余额 | `balance 1 2` → `1扇区2块余额: 70` |
| `read/write s b ...` | 读写数据块（调试用） | — |

PC 端不做同步等待，而是把回包写入字节缓冲，用正则提取卡号与余额，配合 `registerFlag` / `walletPendingOp` 状态机判断当前回包属于哪个业务。

## 目录结构

```
face_demo/
├── FaceDemo.pro          工程文件（含 SEETA_ROOT 与 POST_LINK 部署脚本）
├── deploy_seeta.bat      构建后自动拷贝 DLL / models（纯英文，避免编码截断）
├── main.cpp              程序入口，启动登录窗口
├── mainwindow.*          登录 / 注册窗口
├── managewindow.*        主管理窗口（六个功能页签）
├── registerdialog.*      员工注册对话框
├── mysqlite.*            SQLite 数据访问层
├── myserial.*            串口封装（枚举、打开、收发）
├── mycamera.*            摄像头封装（250ms 定时抓帧）
└── faceengine.*          SeetaFace6 封装（PIMPL 单例）
```

## 关键设计点

- **参数化 SQL**：所有读写走 `prepare/bindValue`，杜绝拼接注入；更新用 `numRowsAffected()` 判断真实影响行数，避免"SQL 成功但没改到任何行"的假成功。
- **表结构平滑升级**：老库缺字段时通过 `ALTER TABLE ... ADD COLUMN` 补齐，用户无需删库。
- **人脸特征存储**：1024 个 `float` 以 `reinterpret_cast` 打成 BLOB 存库，读取时还原，单条约 4KB。
- **删除保护**：更新员工信息用 `CASE WHEN` 保留原 `feature` 字段，避免改姓名时把人脸特征清空；记录表用 `LEFT JOIN` 保证员工删除后考勤记录仍可追溯。
- **UTF-8 分帧**：串口回包按 `QByteArray` 累积再解码，并把上一帧尾部残缺的多字节字符暂扣到下一帧拼接，解决汉字被跨帧劈开出现的乱码菱形符号。
- **模型路径探测**：依次尝试 exe 同级 `models/`、工作目录、`SEETA_ROOT/models`，找不到时给出明确提示而非崩溃。
- **对象生命周期**：对话框关闭用 `deleteLater()`；主窗口对子窗口指针连接 `destroyed` 信号置空，防止悬空指针二次访问崩溃。

## 已知不足与改进方向

- 管理员密码目前明文存储，应改为加盐哈希（如 PBKDF2 / bcrypt）。
- 人脸识别未接入活体检测，照片存在欺骗风险（SeetaFace6 提供 FAS 反欺骗模型，可对接）。
- 人脸推理在 GUI 线程执行，连续识别会掉帧，应移到工作线程或用 QtConcurrent。
- 串口协议为文本、无校验与应答序号，抗干扰和并发能力弱，可改为带 CRC 的二帧协议。
- SQLite 单机单写，多终端联网考勤需换成 MySQL/PostgreSQL 并加服务端。
- 依赖本机绝对路径的 SeetaFace6 库，未做 CMake 与自动下载，跨机器部署仍需手工。

## License

本项目为个人学习与课程作业用途，代码以 MIT 协议开源；SeetaFace6 遵循其上游许可（Apache 2.0），STM32 固件由课程提供，不在本仓库范围内。
