// test_result.cpp - Result 类型单元测试
//
// 测试 Result<T, E> 类型的所有功能

#include <gtest/gtest.h>
#include <string>
#include "common/result.hpp"


using namespace l2fwd::common;


// 定义测试用错误类型
struct test_error {
    int code;
    std::string message;

    test_error() : code(0), message("") {}
    test_error(int c, const std::string& msg) : code(c), message(msg) {}

    bool operator==(const test_error& other) const {
        return code == other.code && message == other.message;
    }
};


// 测试组：ResultBasicOperations
class ResultBasicOperations : public ::testing::Test {
protected:
    void SetUp() override {}
    void TearDown() override {}
};


// ============================================================================
// 基础操作测试
// ============================================================================

TEST_F(ResultBasicOperations, DefaultConstructedResultIsOk) {
    result<int, test_error> r = ok<int, test_error>(42);
    EXPECT_TRUE(r.is_ok());
    EXPECT_FALSE(r.is_err());
    EXPECT_EQ(r.unwrap(), 42);
}


TEST_F(ResultBasicOperations, ConstructFromValue) {
    result<std::string, test_error> r = std::string("hello");
    EXPECT_TRUE(r.is_ok());
    EXPECT_EQ(r.unwrap(), "hello");
}


TEST_F(ResultBasicOperations, ConstructFromError) {
    result<int, test_error> r = test_error(1, "test error");
    EXPECT_TRUE(r.is_err());
    EXPECT_FALSE(r.is_ok());
    EXPECT_EQ(r.unwrap_err().code, 1);
    EXPECT_EQ(r.unwrap_err().message, "test error");
}


TEST_F(ResultBasicOperations, BoolConversion) {
    result<int, test_error> ok_result = ok<int, test_error>(42);
    result<int, test_error> err_result = test_error(1, "error");

    if (ok_result) {
        EXPECT_TRUE(ok_result.is_ok());
    } else {
        FAIL() << "ok_result should be true";
    }

    if (err_result) {
        FAIL() << "err_result should be false";
    } else {
        EXPECT_TRUE(err_result.is_err());
    }
}


// ============================================================================
// 拷贝与移动语义测试
// ============================================================================

TEST_F(ResultBasicOperations, CopyConstructor) {
    result<int, test_error> original = ok<int, test_error>(42);
    result<int, test_error> copy = original;

    EXPECT_TRUE(copy.is_ok());
    EXPECT_EQ(copy.unwrap(), 42);
    EXPECT_TRUE(original.is_ok());  // 原对象仍然有效
    EXPECT_EQ(original.unwrap(), 42);
}


TEST_F(ResultBasicOperations, MoveConstructor) {
    result<std::string, test_error> original = ok<std::string, test_error>(
        std::string("move test"));
    result<std::string, test_error> moved = std::move(original);

    EXPECT_TRUE(moved.is_ok());
    EXPECT_EQ(moved.unwrap(), "move test");
}


TEST_F(ResultBasicOperations, CopyAssignment) {
    result<int, test_error> original = test_error(1, "error");
    result<int, test_error> copy = ok<int, test_error>(0);
    copy = original;

    EXPECT_TRUE(copy.is_err());
    EXPECT_EQ(copy.unwrap_err().code, 1);
}


TEST_F(ResultBasicOperations, MoveAssignment) {
    result<std::string, test_error> original = ok<std::string, test_error>(
        std::string("move assign"));
    result<std::string, test_error> target = ok<std::string, test_error>("");
    target = std::move(original);

    EXPECT_TRUE(target.is_ok());
    EXPECT_EQ(target.unwrap(), "move assign");
}


// ============================================================================
// unwrap 相关操作测试
// ============================================================================

TEST_F(ResultBasicOperations, UnwrapReturnsValue) {
    result<int, test_error> r = ok<int, test_error>(42);
    EXPECT_EQ(r.unwrap(), 42);
}


TEST_F(ResultBasicOperations, UnwrapConst) {
    const result<int, test_error> r = ok<int, test_error>(42);
    EXPECT_EQ(r.unwrap(), 42);
}


TEST_F(ResultBasicOperations, UnwrapOrReturnsValueWhenOk) {
    result<int, test_error> r = ok<int, test_error>(42);
    EXPECT_EQ(r.unwrap_or(100), 42);
}


TEST_F(ResultBasicOperations, UnwrapOrReturnsDefaultWhenErr) {
    result<int, test_error> r = test_error(1, "error");
    EXPECT_EQ(r.unwrap_or(100), 100);
}


TEST_F(ResultBasicOperations, UnwrapErrReturnsError) {
    result<int, test_error> r = test_error(2, "unwrap error");
    EXPECT_EQ(r.unwrap_err().code, 2);
    EXPECT_EQ(r.unwrap_err().message, "unwrap error");
}


TEST_F(ResultBasicOperations, ValueOrNullReturnsPointerWhenOk) {
    result<int, test_error> r = ok<int, test_error>(42);
    int* ptr = r.value_or_null();
    EXPECT_NE(ptr, nullptr);
    EXPECT_EQ(*ptr, 42);
}


TEST_F(ResultBasicOperations, ValueOrNullReturnsNullWhenErr) {
    result<int, test_error> r = test_error(1, "error");
    EXPECT_EQ(r.value_or_null(), nullptr);
}


// ============================================================================
// map 操作测试
// ============================================================================

TEST_F(ResultBasicOperations, MapTransformsValue) {
    result<int, test_error> r = ok<int, test_error>(5);
    auto mapped = r.map([](int x) { return x * 2; });

    EXPECT_TRUE(mapped.is_ok());
    EXPECT_EQ(mapped.unwrap(), 10);
}


TEST_F(ResultBasicOperations, MapPreservesError) {
    result<int, test_error> r = test_error(1, "map error");
    auto mapped = r.map([](int x) { return x * 2; });

    EXPECT_TRUE(mapped.is_err());
    EXPECT_EQ(mapped.unwrap_err().code, 1);
}


TEST_F(ResultBasicOperations, MapChangesValueType) {
    result<int, test_error> r = ok<int, test_error>(42);
    auto mapped = r.map([](int x) { return std::to_string(x); });

    EXPECT_TRUE(mapped.is_ok());
    EXPECT_EQ(mapped.unwrap(), "42");
}


TEST_F(ResultBasicOperations, MapErrTransformsError) {
    result<int, test_error> r = test_error(1, "map_err error");
    auto mapped = r.map_err([](const test_error& e) {
        return test_error(e.code * 10, "mapped: " + e.message);
    });

    EXPECT_TRUE(mapped.is_err());
    EXPECT_EQ(mapped.unwrap_err().code, 10);
    EXPECT_EQ(mapped.unwrap_err().message, "mapped: map_err error");
}


TEST_F(ResultBasicOperations, MapErrPreservesValue) {
    result<int, test_error> r = ok<int, test_error>(42);
    auto mapped = r.map_err([](const test_error& e) {
        return test_error(999, "should not see this");
    });

    EXPECT_TRUE(mapped.is_ok());
    EXPECT_EQ(mapped.unwrap(), 42);
}


// ============================================================================
// and_then 操作测试
// ============================================================================

TEST_F(ResultBasicOperations, AndThenChainsOkResults) {
    result<int, test_error> r1 = ok<int, test_error>(10);

    auto chained = r1.and_then([](int x) {
        return ok<int, test_error>(x * 2);
    });

    EXPECT_TRUE(chained.is_ok());
    EXPECT_EQ(chained.unwrap(), 20);
}


TEST_F(ResultBasicOperations, AndThenShortCircuitsOnErr) {
    result<int, test_error> r1 = test_error(1, "and_then error");

    auto chained = r1.and_then([](int x) {
        return ok<int, test_error>(x * 2);
    });

    EXPECT_TRUE(chained.is_err());
    EXPECT_EQ(chained.unwrap_err().code, 1);
}


TEST_F(ResultBasicOperations, AndThenCanChangeTypes) {
    result<int, test_error> r1 = ok<int, test_error>(42);

    auto chained = r1.and_then([](int x) {
        if (x > 0) {
            return ok<std::string, test_error>("positive");
        }
        return ok<std::string, test_error>("zero or negative");
    });

    EXPECT_TRUE(chained.is_ok());
    EXPECT_EQ(chained.unwrap(), "positive");
}


// ============================================================================
// Result<void> 特化测试
// ============================================================================

class ResultVoidSpecialization : public ::testing::Test {
protected:
    void SetUp() override {}
    void TearDown() override {}
};


TEST_F(ResultVoidSpecialization, DefaultConstructedVoidResultIsOk) {
    result<void, test_error> r = ok<test_error>();
    EXPECT_TRUE(r.is_ok());
    EXPECT_FALSE(r.is_err());
}


TEST_F(ResultVoidSpecialization, VoidResultCanBeConstructedWithError) {
    result<void, test_error> r = test_error(1, "void error");
    EXPECT_TRUE(r.is_err());
    EXPECT_FALSE(r.is_ok());
    EXPECT_EQ(r.unwrap_err().code, 1);
}


TEST_F(ResultVoidSpecialization, VoidResultSupportsBoolConversion) {
    result<void, test_error> ok_result = ok<test_error>();
    result<void, test_error> err_result = test_error(1, "error");

    EXPECT_TRUE(ok_result);
    EXPECT_FALSE(err_result);
}


TEST_F(ResultVoidSpecialization, VoidResultMapErr) {
    result<void, test_error> r = test_error(1, "map_err void");
    auto mapped = r.map_err([](const test_error& e) {
        return test_error(e.code + 100, "mapped");
    });

    EXPECT_TRUE(mapped.is_err());
    EXPECT_EQ(mapped.unwrap_err().code, 101);
}


TEST_F(ResultVoidSpecialization, VoidResultCopy) {
    result<void, test_error> original = ok<test_error>();
    result<void, test_error> copy = original;

    EXPECT_TRUE(copy.is_ok());
}


// ============================================================================
// 辅助函数测试
// ============================================================================

TEST_F(ResultBasicOperations, OkFunctionCreatesOkResult) {
    auto r = ok<int, test_error>(42);
    EXPECT_TRUE(r.is_ok());
    EXPECT_EQ(r.unwrap(), 42);
}


TEST_F(ResultBasicOperations, ErrFunctionCreatesErrResult) {
    auto r = err<test_error>(test_error(5, "err function"));
    EXPECT_TRUE(r.is_err());
    EXPECT_EQ(r.unwrap_err().code, 5);
}


// ============================================================================
// TRY_VALUE 宏测试
// ============================================================================

class TryMacroTests : public ::testing::Test {
protected:
    // 辅助函数：返回成功结果
    static result<int, test_error> compute_ok(int x) {
        return ok<int, test_error>(x * 2);
    }

    // 辅助函数：返回错误结果
    static result<int, test_error> compute_err(int x) {
        (void)x;
        return test_error(100, "compute failed");
    }

    // 辅助函数：使用 TRY_VALUE 的函数
    static result<int, test_error> chain_compute(int x) {
        int v1, v2;
        TRY_VALUE(v1, compute_ok(x));
        TRY_VALUE(v2, compute_ok(v1));
        return ok<int, test_error>(v1 + v2);
    }

    // 辅助函数：使用 TRY_VALUE 并遇到错误
    static result<int, test_error> chain_compute_err(int x) {
        int v1, v2;
        TRY_VALUE(v1, compute_ok(x));
        TRY_VALUE(v2, compute_err(v1));  // 这里会返回错误
        return ok<int, test_error>(v1 + v2);
    }
};


TEST_F(TryMacroTests, TryValueReturnsOkOnSuccess) {
    auto r = chain_compute(5);
    EXPECT_TRUE(r.is_ok());
    // compute_ok(5) = 10, compute_ok(10) = 20, result = 10 + 20 = 30
    EXPECT_EQ(r.unwrap(), 30);
}


TEST_F(TryMacroTests, TryValuePropagatesError) {
    auto r = chain_compute_err(5);
    EXPECT_TRUE(r.is_err());
    EXPECT_EQ(r.unwrap_err().code, 100);
    EXPECT_EQ(r.unwrap_err().message, "compute failed");
}


TEST_F(TryMacroTests, TryValueWithFirstError) {
    auto r = compute_err(5);
    EXPECT_TRUE(r.is_err());
    EXPECT_EQ(r.unwrap_err().code, 100);
}


// ============================================================================
// 复杂类型测试
// ============================================================================

TEST_F(ResultBasicOperations, ResultWithComplexValue) {
    std::vector<int> vec = {1, 2, 3, 4, 5};
    result<std::vector<int>, test_error> r = ok<std::vector<int>, test_error>(
        std::move(vec));

    EXPECT_TRUE(r.is_ok());
    auto& result_vec = r.unwrap();
    EXPECT_EQ(result_vec.size(), 5);
    EXPECT_EQ(result_vec[0], 1);
}


TEST_F(ResultBasicOperations, ResultWithMapOfVectors) {
    result<std::vector<int>, test_error> r = ok<std::vector<int>, test_error>(
        std::vector<int>{1, 2, 3});

    auto mapped = r.map([](const std::vector<int>& v) {
        return v.size();
    });

    EXPECT_TRUE(mapped.is_ok());
    EXPECT_EQ(mapped.unwrap(), 3);
}


// ============================================================================
// 边界条件测试
// ============================================================================

TEST_F(ResultBasicOperations, SelfAssignment) {
    result<int, test_error> r = ok<int, test_error>(42);
    r = r;
    EXPECT_TRUE(r.is_ok());
    EXPECT_EQ(r.unwrap(), 42);
}


TEST_F(ResultBasicOperations, MultipleUnwrapCalls) {
    result<int, test_error> r = ok<int, test_error>(42);
    EXPECT_EQ(r.unwrap(), 42);
    EXPECT_EQ(r.unwrap(), 42);
    EXPECT_EQ(r.unwrap(), 42);
}


TEST_F(ResultBasicOperations, ResultWithPointer) {
    int value = 42;
    result<int*, test_error> r = ok<int*, test_error>(&value);
    EXPECT_TRUE(r.is_ok());
    EXPECT_EQ(*r.unwrap(), 42);
}


// ============================================================================
// 性能相关测试（验证 noexcept）
// ============================================================================

TEST_F(ResultBasicOperations, MoveConstructorIsNoexcept) {
    EXPECT_TRUE((std::is_nothrow_move_constructible<
        result<int, test_error>>::value));
}


TEST_F(ResultBasicOperations, CopyConstructorIsNoexcept) {
    // 仅当 T 和 E 的拷贝构造都是 noexcept 时，result 的拷贝构造才是 noexcept
    // test_error 包含 std::string，可能不是 noexcept
    EXPECT_TRUE((std::is_nothrow_copy_constructible<
        result<int, unit_error>>::value));
}


TEST_F(ResultBasicOperations, MoveAssignmentIsNoexcept) {
    EXPECT_TRUE((std::is_nothrow_move_assignable<
        result<int, test_error>>::value));
}


TEST_F(ResultBasicOperations, CopyAssignmentIsNoexcept) {
    // 同上，仅测试 unit_error 版本
    EXPECT_TRUE((std::is_nothrow_copy_assignable<
        result<int, unit_error>>::value));
}


TEST_F(ResultVoidSpecialization, VoidResultMoveIsNoexcept) {
    EXPECT_TRUE((std::is_nothrow_move_constructible<
        result<void, test_error>>::value));
}


// ============================================================================
// 链式调用复杂场景测试
// ============================================================================

TEST_F(ResultBasicOperations, ComplexChaining) {
    // 模拟一个处理流水线：验证 -> 转换 -> 格式化
    result<int, test_error> r = ok<int, test_error>(10);

    auto result = r
        .map([](int x) { return x * 2; })           // 20
        .map([](int x) { return x + 5; })           // 25
        .map([](int x) { return std::to_string(x); });

    EXPECT_TRUE(result.is_ok());
    EXPECT_EQ(result.unwrap(), "25");
}


TEST_F(ResultBasicOperations, ChainingWithErrorPropagation) {
    result<int, test_error> r = test_error(1, "initial error");

    auto result = r
        .map([](int x) { return x * 2; })           // 不会执行
        .map([](int x) { return x + 5; })           // 不会执行
        .map([](int x) { return std::to_string(x); });  // 不会执行

    EXPECT_TRUE(result.is_err());
    EXPECT_EQ(result.unwrap_err().message, "initial error");
}


TEST_F(ResultBasicOperations, AndThenWithMultipleSteps) {
    // 验证和的函数
    auto validate = [](int x) -> result<int, test_error> {
        if (x < 0) {
            return test_error(1, "negative value");
        }
        return ok<int, test_error>(x);
    };

    // 加倍的函数
    auto double_value = [](int x) -> result<int, test_error> {
        return ok<int, test_error>(x * 2);
    };

    result<int, test_error> r = ok<int, test_error>(5);

    auto result = r
        .and_then(validate)
        .and_then(double_value)
        .and_then(validate);

    EXPECT_TRUE(result.is_ok());
    EXPECT_EQ(result.unwrap(), 10);
}


TEST_F(ResultBasicOperations, AndThenShortCircuitsAtFirstError) {
    auto validate = [](int x) -> result<int, test_error> {
        if (x < 0) {
            return test_error(1, "negative value");
        }
        return ok<int, test_error>(x);
    };

    auto fail = [](int x) -> result<int, test_error> {
        (void)x;
        return test_error(2, "always fails");
    };

    result<int, test_error> r = ok<int, test_error>(5);

    auto result = r
        .and_then(validate)     // 成功
        .and_then(fail)         // 失败
        .and_then(validate);    // 不会执行

    EXPECT_TRUE(result.is_err());
    EXPECT_EQ(result.unwrap_err().code, 2);
}
