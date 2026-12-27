# Rev C 命令与界面

ASCII，行尾 CR，回包 CRLF。256 字节接收缓冲。上一行全部回复结束前不得继续发送。多命令以分号分隔，遇 ?? 后续不执行，先前部分可能已生效。ST、HE 多行处理。支持长数字中的逗号。下表 x 表示 A/B/C/D。

| 功能 | 命令 | 约束 |
|---|---|---|
| 通道 | xD xW xS xP QD QW | 延时 0 到 10 s，宽度 2 ns 到 10 s，10 ps 步进 |
| 暂存 | AU IN UN | AU 1 行末自动应用，IN 和 UN 影响全部待生效值 |
| 触发 | TR TL TD SY FI FE | 阈值 0.25 到 3.30 V，80 MHz 内触发分频至少 5，TD 0 取消分频 |
| 脉冲串 | BN BM BU | N/M 最多 32 位无符号，单串需 M 不小于 N |
| 门控 | GA | OFF、OUT、IN、POS、NEG、TE、HI、BU、RE、FI |
| 时钟 | CL CT CL SA | 微调 0 到 4095，保存到 Flash 需确认 |
| 设备 | ID ST SA RE LO DE RU DE RS | 召回、复位和演示可能改变实际输出 |
| 诊断 | SH US IR ER | SH、US、ER 可清零，IR 只读 |
| 工具 | WA VE CO HE | 等待单位为微秒，长等待阻塞设备命令执行 |

POS OFF 保持低，NEG OFF 保持高。内部触发率上限取 16 MHz 与 1/(最大有效延时加脉宽 + 60 ns) 较小值。安装设置或更改触发、门控、脉冲串可能中断当前周期，重使能约需 350 µs。
