#ifndef L2FWD_COMMON_RESULT_HPP
#define L2FWD_COMMON_RESULT_HPP


#include <cassert>
#include <type_traits>
#include <utility>


namespace l2fwd {
namespace common {


/// @brief 通用错误类型基类
/// 用于 Result<T, E> 中无需额外错误信息的场景
class unit_error {
public:
    unit_error() = default;
};


/// @brief Result 类型 - 表示可能失败的操作结果
/// @tparam T 成功值类型
/// @tparam E 错误类型
template <typename T, typename E = unit_error>
class result {
public:
    using value_type = T;
    using error_type = E;

    // ========================================================================
    // 构造函数
    // ========================================================================

    /// @brief 禁用默认构造
    result() = delete;

    /// @brief 从成功值构造（隐式）
    /// 仅当参数类型不是 E 时启用
    template <typename U,
              typename std::enable_if<
                  !std::is_same<typename std::decay<U>::type, E>::value,
                  int>::type = 0>
    result(U&& value,
           typename std::enable_if<
               std::is_constructible<T, U>::value,
               int>::type = 0) noexcept(std::is_nothrow_constructible<T, U>::value)
        : has_value_(true) {
        new (&storage_.value) T(std::forward<U>(value));
    }

    /// @brief 从错误值构造（隐式）
    result(const E& error) noexcept(std::is_nothrow_copy_constructible<E>::value)
        : has_value_(false) {
        new (&storage_.error) E(error);
    }

    /// @brief 从错误值构造（移动）
    result(E&& error) noexcept(std::is_nothrow_move_constructible<E>::value)
        : has_value_(false) {
        new (&storage_.error) E(std::move(error));
    }

    /// @brief 拷贝构造函数
    result(const result& other) noexcept(
        std::is_nothrow_copy_constructible<T>::value &&
        std::is_nothrow_copy_constructible<E>::value)
        : has_value_(other.has_value_) {
        if (has_value_) {
            new (&storage_.value) T(other.storage_.value);
        } else {
            new (&storage_.error) E(other.storage_.error);
        }
    }

    /// @brief 移动构造函数
    result(result&& other) noexcept(
        std::is_nothrow_move_constructible<T>::value &&
        std::is_nothrow_move_constructible<E>::value)
        : has_value_(other.has_value_) {
        if (has_value_) {
            new (&storage_.value) T(std::move(other.storage_.value));
        } else {
            new (&storage_.error) E(std::move(other.storage_.error));
        }
    }

    /// @brief 析构函数
    ~result() {
        destroy();
    }

    // ========================================================================
    // 赋值运算符
    // ========================================================================

    /// @brief 拷贝赋值运算符
    result& operator=(const result& other) noexcept(
        std::is_nothrow_copy_assignable<T>::value &&
        std::is_nothrow_copy_assignable<E>::value) {
        if (this != &other) {
            destroy();
            has_value_ = other.has_value_;
            if (has_value_) {
                new (&storage_.value) T(other.storage_.value);
            } else {
                new (&storage_.error) E(other.storage_.error);
            }
        }
        return *this;
    }

    /// @brief 移动赋值运算符
    result& operator=(result&& other) noexcept(
        std::is_nothrow_move_assignable<T>::value &&
        std::is_nothrow_move_assignable<E>::value) {
        if (this != &other) {
            destroy();
            has_value_ = other.has_value_;
            if (has_value_) {
                new (&storage_.value) T(std::move(other.storage_.value));
            } else {
                new (&storage_.error) E(std::move(other.storage_.error));
            }
        }
        return *this;
    }

    // ========================================================================
    // 查询操作
    // ========================================================================

    /// @brief 是否包含成功值
    bool is_ok() const noexcept {
        return has_value_;
    }

    /// @brief 是否包含错误值
    bool is_err() const noexcept {
        return !has_value_;
    }

    /// @brief bool 转换运算符（用于 if 判断）
    explicit operator bool() const noexcept {
        return has_value_;
    }

    // ========================================================================
    // 取值操作
    // ========================================================================

    /// @brief 获取成功值（断言成功）
    T& unwrap() & noexcept {
        assert(has_value_ && "unwrap() called on error result");
        return storage_.value;
    }

    /// @brief 获取成功值（const 版本）
    const T& unwrap() const& noexcept {
        assert(has_value_ && "unwrap() called on error result");
        return storage_.value;
    }

    /// @brief 获取成功值（右值引用版本）
    T&& unwrap() && noexcept {
        assert(has_value_ && "unwrap() called on error result");
        return std::move(storage_.value);
    }

    /// @brief 获取错误值（断言错误）
    E& unwrap_err() & noexcept {
        assert(!has_value_ && "unwrap_err() called on ok result");
        return storage_.error;
    }

    /// @brief 获取错误值（const 版本）
    const E& unwrap_err() const& noexcept {
        assert(!has_value_ && "unwrap_err() called on ok result");
        return storage_.error;
    }

    /// @brief 获取成功值或默认值
    T unwrap_or(T default_value) const noexcept(
        std::is_nothrow_copy_constructible<T>::value) {
        return has_value_ ? storage_.value : default_value;
    }

    /// @brief 获取成功值的指针（仅当成功时）
    T* value_or_null() noexcept {
        return has_value_ ? &storage_.value : nullptr;
    }

    /// @brief 获取成功值的指针（const 版本）
    const T* value_or_null() const noexcept {
        return has_value_ ? &storage_.value : nullptr;
    }

    // ========================================================================
    // 函数式操作
    // ========================================================================

    /// @brief 映射成功值
    template <typename F, typename U = typename std::result_of<F(T&)>::type>
    result<U, E> map(F&& func) noexcept(
        noexcept(func(std::declval<T&>()))) {
        if (has_value_) {
            return result<U, E>(func(storage_.value));
        }
        return result<U, E>(storage_.error);
    }

    /// @brief 映射错误值
    template <typename F, typename G = typename std::result_of<F(E&)>::type>
    result<T, G> map_err(F&& func) noexcept(
        noexcept(func(std::declval<E&>()))) {
        if (!has_value_) {
            return result<T, G>(func(storage_.error));
        }
        return result<T, G>(std::move(storage_.value));
    }

    /// @brief 链式调用（返回 result）
    template <typename F, typename R = typename std::result_of<F(T&)>::type>
    R and_then(F&& func) noexcept(
        noexcept(func(std::declval<T&>()))) {
        static_assert(is_result<R>::value, "and_then requires function returning result");
        if (has_value_) {
            return func(storage_.value);
        }
        return R(storage_.error);
    }

    // ========================================================================
    // 类型特征
    // ========================================================================

    template <typename U, typename G>
    friend class result;

private:
    /// @brief 类型特征：检测是否为 result 类型
    template <typename U>
    struct is_result : std::false_type {};

    template <typename U, typename G>
    struct is_result<result<U, G>> : std::true_type {};

    union storage {
        T value;
        E error;

        storage() {}
        ~storage() {}
    };

    void destroy() noexcept {
        if (has_value_) {
            storage_.value.~T();
        } else {
            storage_.error.~E();
        }
    }

    storage storage_;
    bool has_value_;
};


/// @brief Result<void> 特化 - 用于无返回值的操作
template <typename E>
class result<void, E> {
public:
    using value_type = void;
    using error_type = E;

    // ========================================================================
    // 构造函数
    // ========================================================================

    /// @brief 默认构造表示成功
    result() noexcept : has_value_(true) {}

    /// @brief 从错误值构造（隐式）
    result(E&& error) noexcept(std::is_nothrow_move_constructible<E>::value)
        : has_value_(false) {
        new (&storage_.error) E(std::move(error));
    }

    /// @brief 从错误值构造（隐式）
    result(const E& error) noexcept(std::is_nothrow_copy_constructible<E>::value)
        : has_value_(false) {
        new (&storage_.error) E(error);
    }

    /// @brief 拷贝构造函数
    result(const result& other) noexcept(
        std::is_nothrow_copy_constructible<E>::value)
        : has_value_(other.has_value_) {
        if (!has_value_) {
            new (&storage_.error) E(other.storage_.error);
        }
    }

    /// @brief 移动构造函数
    result(result&& other) noexcept(
        std::is_nothrow_move_constructible<E>::value)
        : has_value_(other.has_value_) {
        if (!has_value_) {
            new (&storage_.error) E(std::move(other.storage_.error));
        }
    }

    /// @brief 析构函数
    ~result() {
        destroy();
    }

    // ========================================================================
    // 赋值运算符
    // ========================================================================

    /// @brief 拷贝赋值运算符
    result& operator=(const result& other) noexcept(
        std::is_nothrow_copy_assignable<E>::value) {
        if (this != &other) {
            destroy();
            has_value_ = other.has_value_;
            if (!has_value_) {
                new (&storage_.error) E(other.storage_.error);
            }
        }
        return *this;
    }

    /// @brief 移动赋值运算符
    result& operator=(result&& other) noexcept(
        std::is_nothrow_move_assignable<E>::value) {
        if (this != &other) {
            destroy();
            has_value_ = other.has_value_;
            if (!has_value_) {
                new (&storage_.error) E(std::move(other.storage_.error));
            }
        }
        return *this;
    }

    // ========================================================================
    // 查询操作
    // ========================================================================

    /// @brief 是否包含成功值
    bool is_ok() const noexcept {
        return has_value_;
    }

    /// @brief 是否包含错误值
    bool is_err() const noexcept {
        return !has_value_;
    }

    /// @brief bool 转换运算符（用于 if 判断）
    explicit operator bool() const noexcept {
        return has_value_;
    }

    // ========================================================================
    // 取值操作
    // ========================================================================

    /// @brief 获取错误值（断言错误）
    E& unwrap_err() & noexcept {
        assert(!has_value_ && "unwrap_err() called on ok result");
        return storage_.error;
    }

    /// @brief 获取错误值（const 版本）
    const E& unwrap_err() const& noexcept {
        assert(!has_value_ && "unwrap_err() called on ok result");
        return storage_.error;
    }

    // ========================================================================
    // 函数式操作
    // ========================================================================

    /// @brief 映射错误值
    template <typename F, typename G = typename std::result_of<F(E&)>::type>
    result<void, G> map_err(F&& func) noexcept(
        noexcept(func(std::declval<E&>()))) {
        if (!has_value_) {
            return result<void, G>(func(storage_.error));
        }
        return result<void, G>();
    }

private:
    union storage {
        E error;

        storage() {}
        ~storage() {}
    };

    void destroy() noexcept {
        if (!has_value_) {
            storage_.error.~E();
        }
    }

    storage storage_;
    bool has_value_;
};


/// @brief 创建成功结果（单参数版本，错误类型默认为 unit_error）
template <typename T>
result<typename std::decay<T>::type, unit_error> ok(T&& value) noexcept(
    std::is_nothrow_move_constructible<typename std::decay<T>::type>::value) {
    return result<typename std::decay<T>::type, unit_error>(std::forward<T>(value));
}


/// @brief 创建成功结果（双参数版本，显式指定错误类型）
/// T 是值类型，E 是错误类型，U 是传入的参数类型
template <typename T, typename E, typename U>
result<T, E> ok(U&& value) noexcept(
    std::is_nothrow_constructible<T, U>::value) {
    return result<T, E>(std::forward<U>(value));
}


/// @brief 创建 void 成功结果（无参数，默认错误类型）
inline result<void, unit_error> ok() noexcept {
    return result<void, unit_error>();
}


/// @brief 创建 void 成功结果（指定错误类型）
template <typename E>
inline result<void, E> ok() noexcept {
    return result<void, E>();
}


/// @brief 创建错误结果
/// 注意：这里 E 是错误类型，T 默认为 unit_error
template <typename T = unit_error, typename E>
result<T, E> err(E&& error) noexcept(
    std::is_nothrow_move_constructible<E>::value) {
    return result<T, E>(std::forward<E>(error));
}


/// @brief TRY_VALUE 宏 - 用于错误传播并绑定变量
/// 如果表达式返回错误，则立即返回该错误；否则将成功值赋给变量
/// 注意：var 需要在使用前已声明
#define TRY_VALUE(var, expr) \
    do { \
        auto _try_temp_result_##var = (expr); \
        if (_try_temp_result_##var.is_err()) { \
            return _try_temp_result_##var; \
        } \
        var = std::move(_try_temp_result_##var).unwrap(); \
    } while (0)


/// @brief TRY 宏 - 简化版错误传播（不绑定变量）
#define TRY(expr) \
    do { \
        auto _try_result = (expr); \
        if (_try_result.is_err()) { \
            return _try_result; \
        } \
    } while (0)


} // namespace common
} // namespace l2fwd


#endif // L2FWD_COMMON_RESULT_HPP
