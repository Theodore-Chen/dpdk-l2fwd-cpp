# C++ 编程规范

> 本规范适用于 C++17 标准，遵循 STL 和 Linux 内核命名风格。

---

## 一、命名规范

统一使用 **snake_case** 命名风格。

| 类型 | 命名风格 | 示例 |
|------|---------|------|
| 函数 | snake_case | `init_port()`, `parse_packet()` |
| 局部变量 | snake_case | `port_id`, `packet_count` |
| 成员变量 | snake_case + `_` 后缀 | `port_id_`, `buffer_`, `m_initialized` |
| 类与结构体 | snake_case | `port_manager`, `packet_data`, `eal_initializer` |
| 类型别名 | `_type` 后缀 | `value_type`, `size_type`, `callback_type` |
| 常量 | 全大写+下划线 | `MAX_BUFFER_SIZE`, `DEFAULT_PORT_COUNT` |
| 枚举值 | 全大写+下划线 | `COLOR_RED`, `STATE_RUNNING` |
| 宏 | 全大写+下划线 | `LOG_ERROR`, `ASSERT_TRUE` |

**参考**：STL (`std::vector`, `std::unique_ptr`), Linux 内核 (`task_struct`, `sk_buff`)

---

## 二、代码风格

| 规则 | 要求 |
|------|------|
| 行宽限制 | 不超过 120 个字符 |
| 函数长度 | 不超过 50 行（非空非注释），只做一件事情 |
| 大括号 | `if`/循环语句必须使用大括号，即使只有一行 |
| 缩进 | 使用 4 个空格，禁止 Tab |
| 空行 | 合理使用，禁止连续三个空行 |
| 无用代码 | 直接删除，不要注释掉 |
| 注释语言 | 必须使用中文（SPDX 标识除外） |

---

## 三、类型系统

### 3.1 类型转换

- 使用 **C++ 风格转换**，禁止 C 风格转换
- **优先使用**：`static_cast`（相对安全）
- **避免使用**：`dynamic_cast`、`reinterpret_cast`、`const_cast`
- 使用 `nullptr` 代替 `NULL` 或 `0`

### 3.2 常量与变量

- **禁止宏表示常量**：使用 `const` 或 `constexpr`
- **禁止魔鬼数字**：数字必须有语义说明或定义为具名常量
- **变量就近声明**：使用时才声明并初始化
- **避免全局变量**：考虑使用单例模式，全局函数放入命名空间
- **匿名 namespace**：`.cpp` 文件中不需要导出的内容使用匿名 `namespace` 封装

---

## 四、内存管理

- **RAII 原则**：资源获取即初始化，使用对象生命周期管理资源
- **智能指针**：优先使用 `std::unique_ptr`/`std::shared_ptr`，禁用裸指针管理资源
- **禁止混用**：`malloc/free`、`new/delete`、`new[]/delete[]` 严禁混用
- **禁止操作**：禁止返回栈内存地址、禁止 Use-After-Free、禁止双重释放
- **非 POD 对象**：禁止用 `memcpy_s`、`memset_s` 初始化非 POD 对象

---

## 五、函数设计

- **参数个数**：不超过 5 个
- **参数传递**：使用引用代替指针，不需要修改的形参使用 `const`
- **避免 `void*`**：使用强类型参数
- **const 成员函数**：不修改成员变量的函数使用 `const` 修饰
- **禁止虚函数调用**：构造函数和析构函数中禁止调用虚函数

---

## 六、类与对象

- **成员变量初始化**：必须显式初始化
- **虚析构函数**：基类的析构函数应该声明为 `virtual`
- **拷贝控制**：拷贝构造函数和拷贝赋值操作符应成对出现或明确禁止（`= delete`）
- **禁止虚函数默认参数**：虚函数不允许声明缺省参数值
- **override/final**：重写虚函数时使用 `override` 或 `final` 关键字

---

## 七、现代 C++ 特性（C++17）

### 7.1 版本限制

- 只允许使用 **C++17** 标准，禁止使用 C++20 及以上特性

### 7.2 auto 使用限制

除以下情况外，**禁止使用 `auto`**：

| 允许场景 | 示例 |
|---------|------|
| lambda 表达式 | `auto func = []() { ... };` |
| 结构化绑定 | `auto [a, b] = pair;` |
| STL 迭代器 | `auto it = vec.begin();` |

其他情况必须显式写出完整类型名。

### 7.3 其他特性

- 使用 `nullptr` 代替 `NULL`
- 使用 `override`/`final` 明确虚函数重写意图
- 使用 `= delete` 删除不需要的函数
- 使用标准头文件 `<cstdlib>` 而非 `<stdlib.h>`

---

## 八、异常处理

本项目采用**混合异常策略**，根据代码路径类型选择不同的错误处理方式。

### 8.1 数据面路径（热路径）— 禁止异常

**适用范围**：
- 数据包接收 (`rx_burst`, `rte_eth_rx_burst`)
- 路由查找 (`lookup`, `lpm`, `em`, `fib`, `acl`)
- MAC 地址更新 (`mac_update`)
- 数据包发送 (`tx_burst`, `rte_eth_tx_burst`)

**错误处理方式**：
- 使用返回值表示成功/失败
- 使用 `std::optional<T>` 表示可能失败的操作
- 使用特殊值（如 `INVALID_PORT_ID`）表示无效结果
- 热路径函数应标记 `noexcept`

```cpp
// 正确：数据面使用返回值
std::optional<port_id> lookup_route(ipv4_address ip) noexcept {
    return found ? std::optional<port_id>(port) : std::nullopt;
}

// 错误：数据面抛出异常
port_id lookup_route(ipv4_address ip) {
    if (!found) throw route_error("Not found");  // 禁止！
}
```

### 8.2 控制面路径（冷路径）— 允许异常

**适用范围**：
- EAL 初始化
- 端口/队列配置
- 内存池创建
- 路由表配置
- 参数验证

**异常使用规范**：
- 使用自定义异常类（继承 `std::runtime_error`）
- 异常消息应包含足够的上下文信息
- 在模块边界捕获并处理异常

**已定义的异常类**：
```
port_error, mempool_error, queue_error, lcore_config_error,
signal_error, config_error, eal_error, framework_error,
rx_adapter_error, event_worker_error, tx_adapter_error, event_error
```

### 8.3 noexcept 使用指南

**必须标记 noexcept 的情况**：
- 析构函数
- 移动构造函数和移动赋值运算符
- 数据面路径的所有函数
- swap 函数

```cpp
class tx_buffer {
public:
    // 数据面函数 - noexcept
    uint16_t burst(uint16_t port_id, uint16_t queue_id) noexcept;
    void flush(uint16_t port_id) noexcept;

    // 控制面函数 - 可以抛出异常
    void configure(const tx_buffer_config& config);
};
```

---

## 九、并发编程

- **锁保护**：所有临界区必须通过互斥锁保护
- **锁粒度**：最小化，避免死锁的加锁顺序约定
- **禁止阻塞**：禁止在持有锁期间调用可能阻塞或回调用户代码的函数
- **避免竞态条件**：访问共享数据时使用适当的同步机制

---

## 十、安全编程

- **禁止不安全函数**：禁用 `gets`、`strcpy`、`sprintf`，使用 `strncpy_s`、`snprintf`、`memcpy_s` 等
- **输入校验**：所有外部输入必须做长度、范围、类型校验与白名单过滤
- **避免未定义行为**：整数溢出、符号转换错误、除零、空指针解引用等
- **表达式安全**：含有自增/自减的表达式中禁止再次引用该变量

---

## 十一、质量保证

### 11.1 可维护性指标

| 指标 | 要求 |
|------|------|
| 函数长度 | ≤ 50 行 |
| 圈复杂度 | ≤ 10 |
| 参数个数 | ≤ 5 个 |
| 单文件函数数量 | ≤ 20 个 |

### 11.2 测试与静态检查

- **静态检查**：所有代码必须通过 PC-Lint、Cppcheck、Coverity 等工具扫描，零高危告警
- **单元测试**：每个模块提供完备的单元测试用例与边界值覆盖报告
- **代码覆盖率**：建议达到 70% 以上