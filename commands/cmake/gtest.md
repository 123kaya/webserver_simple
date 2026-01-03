# 断言
GoogleTest 断言是类似于函数调用的宏。你通过对类的行为进行断言来测试一个类或函数。当一个断言失败时，GoogleTest 会打印断言的源文件和行号位置，以及一条失败消息。你也可以提供一个自定义的失败消息，它会被附加到 GoogleTest 的消息中。

断言成对出现，它们测试相同的事情，但对当前函数有不同的影响。 ASSERT_* 版本在失败时生成致命失败，并 中止当前函数。 EXPECT_* 版本生成非致命失败，不会中止当前函数。通常，EXPECT_* 是首选的，因为它们允许在一个测试中报告多个失败。但是，如果当所讨论的断言失败时继续进行没有意义，你应该使用 ASSERT_*。

由于失败的 ASSERT_* 会立即从当前函数返回，可能会跳过它之后的清理代码，因此可能会导致空间泄漏。根据泄漏的性质，可能值得修复，也可能不值得修复 - 因此如果除了断言错误之外还收到堆检查器错误，请记住这一点。

要提供自定义失败消息，只需使用 << 运算符或此类运算符的序列将其流式传输到宏中。
```c++
ASSERT_EQ(x.size(), y.size()) << "Vectors x and y are of unequal length";

for (int i = 0; i < x.size(); ++i) {
  EXPECT_EQ(x[i], y[i]) << "Vectors x and y differ at index " << i;
}
```

# 简单测试
要创建一个测试：
1. 使用 TEST() 宏来定义和命名一个测试函数。这些是普通的 C++ 函数，不返回值。
2. 在这个函数中，除了你想要包含的任何有效的 C++ 语句之外，使用各种 GoogleTest 断言来检查值。
3. 测试的结果由断言决定；如果测试中的任何断言失败（无论是致命的还是非致命的），或者如果测试崩溃，则整个测试失败。否则，它会成功。

第一个 参数是测试套件的名称，第二个 参数是测试在测试套件中的名称。这两个名称必须是有效的 C++ 标识符，并且不应包含任何下划线 (_)。
```c++
// Tests factorial of 0.
TEST(FactorialTest, HandlesZeroInput) {
  EXPECT_EQ(Factorial(0), 1);
}

// Tests factorial of positive numbers.
TEST(FactorialTest, HandlesPositiveInput) {
  EXPECT_EQ(Factorial(1), 1);
  EXPECT_EQ(Factorial(2), 2);
  EXPECT_EQ(Factorial(3), 6);
  EXPECT_EQ(Factorial(8), 40320);
}
```
GoogleTest 通过测试套件对测试结果进行分组，因此逻辑上相关的测试应该位于同一个测试套件中；换句话说，它们的 TEST() 的第一个参数应该相同。在上面的例子中，我们有两个测试，HandlesZeroInput 和 HandlesPositiveInput，它们属于同一个测试套件 FactorialTest。

# 测试夹具 为多个测试使用相同的数据配置
如果你发现自己编写的两个或多个测试操作类似的数据，你可以使用测试夹具。测试夹具是一个继承自 testing::Test 的类，用于设置测试环境和清理资源。这允许你为几个不同的测试重用相同的对象配置。

多个测试用例可以共享相同的测试环境，测试夹具中的成员变量和方法可以在多个测试用例中复用。

每个测试用例运行前会自动调用测试夹具的 SetUp 方法进行初始化，运行后会自动调用 TearDown 方法进行清理。

要创建夹具：
1. 从 testing::Test 派生一个类。以 protected: 开始它的主体，因为我们希望从子类访问夹具成员。
2. 在类内部，声明你计划使用的任何对象。
3. 如有必要，编写一个默认构造函数或 SetUp() 函数来为每个测试准备对象。一个常见的错误是将 SetUp() 拼写为 Setup()，其中 u 是小写的 - 在 C++11 中使用 override 来确保你正确拼写了它。
4. 如有必要，编写一个析构函数或 TearDown() 函数来释放你在 SetUp() 中分配的任何资源。
5. 如果需要，定义子程序供你的测试共享。

当使用夹具时，使用 TEST_F() 而不是 TEST()，因为它允许你访问测试夹具中的对象和子程序。

由于C++宏系统的限制，我们无法创建一个单一的宏来处理两种不同类型的测试，而必须使用两个不同的宏（TEST和TEST_F）来分别处理。。我们必须首先定义一个测试夹具类，然后才能在 TEST_F() 中使用它，否则你会收到编译器错误 “virtual outside class declaration”。

示例，需测试类
```c++
template <typename E>  // E is the element type.
class Queue {
 public:
  Queue();
  void Enqueue(const E& element);
  E* Dequeue();  // Returns NULL if the queue is empty.
  size_t size() const;
  ...
};
```
首先，定义一个夹具类。
```c++
class QueueTest : public testing::Test {
 protected:
  QueueTest() {
     // q0_ remains empty
     q1_.Enqueue(1);
     q2_.Enqueue(2);
     q2_.Enqueue(3);
  }

  // ~QueueTest() override = default;

  Queue<int> q0_;
  Queue<int> q1_;
  Queue<int> q2_;
};
```
在这种情况下，我们不需要定义析构函数或 TearDown() 方法，因为编译器生成的隐式析构函数将执行所有必要的清理。

现在我们将使用 TEST_F() 和这个夹具编写测试。
```c++
TEST_F(QueueTest, IsEmptyInitially) {
  EXPECT_EQ(q0_.size(), 0);
}

TEST_F(QueueTest, DequeueWorks) {
  int* n = q0_.Dequeue();
  EXPECT_EQ(n, nullptr);

  n = q1_.Dequeue();
  ASSERT_NE(n, nullptr);
  EXPECT_EQ(*n, 1);
  EXPECT_EQ(q1_.size(), 0);
  delete n;

  n = q2_.Dequeue();
  ASSERT_NE(n, nullptr);
  EXPECT_EQ(*n, 2);
  EXPECT_EQ(q2_.size(), 1);
  delete n;
}
```
每个TEST_F会创建该夹具的实例，保证测试之间隔离。


# 调用测试
在定义了你的测试之后，你可以使用 RUN_ALL_TESTS() 来运行它们，如果所有测试都成功，则返回 0，否则返回 1。请注意，RUN_ALL_TESTS() 运行你链接单元中的所有测试——它们可以来自不同的测试套件，甚至来自不同的源文件。

> 重要提示：你不能忽略 RUN_ALL_TESTS() 的返回值，否则你会收到编译器错误。这种设计的理由是，自动化测试服务根据其退出代码而不是 stdout/stderr 输出确定测试否已通过；因此你的 main() 函数必须返回 RUN_ALL_TESTS() 的值。
此外，你应该只调用 RUN_ALL_TESTS() 一次。多次调用它会与一些高级 GoogleTest 功能（例如，线程安全的死亡测试）冲突，因此不支持。

# 编写main函数
大多数用户不需要编写自己的 main 函数，而是与 gtest_main （而不是 gtest）链接，后者定义了一个合适的入口点。

如果你编写自己的 main 函数，它应该返回 RUN_ALL_TESTS() 的值。
```c++
#include "this/package/foo.h"

#include <gtest/gtest.h>

namespace my {
namespace project {
namespace {

// The fixture for testing class Foo.
class FooTest : public testing::Test {
 protected:
  // You can remove any or all of the following functions if their bodies would
  // be empty.

  FooTest() {
     // You can do set-up work for each test here.
  }

  ~FooTest() override {
     // You can do clean-up work that doesn't throw exceptions here.
  }

  // If the constructor and destructor are not enough for setting up
  // and cleaning up each test, you can define the following methods:

  void SetUp() override {
     // Code here will be called immediately after the constructor (right
     // before each test).
  }

  void TearDown() override {
     // Code here will be called immediately after each test (right
     // before the destructor).
  }

  // Class members declared here can be used by all tests in the test suite
  // for Foo.
};

// Tests that the Foo::Bar() method does Abc.
TEST_F(FooTest, MethodBarDoesAbc) {
  const std::string input_filepath = "this/package/testdata/myinputfile.dat";
  const std::string output_filepath = "this/package/testdata/myoutputfile.dat";
  Foo f;
  EXPECT_EQ(f.Bar(input_filepath, output_filepath), 0);
}

// Tests that Foo does Xyz.
TEST_F(FooTest, DoesXyz) {
  // Exercises the Xyz feature of Foo.
}

}  // namespace
}  // namespace project
}  // namespace my

int main(int argc, char **argv) {
  testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
```
testing::InitGoogleTest() 函数解析命令行的 GoogleTest 标志，并删除所有识别的标志。这允许用户通过各种标志控制测试程序的行为.

-lgtest_main 链接时，会自动调用内置的main函数，否则需要自己编写main函数。