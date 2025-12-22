## 想法
允许将子类类型的指针赋值给父类类型的指针，然后实现**用基类的指针/引用，调用派生类的成员函数**。
* 其目的是为了代码重用，不管传来的是哪个类的对象，都可以通过同一个接口调用适应于该对象的方法。

### 静态多态VS动态多态
| 类型              | 说明      | 绑定方式        |
| --------------- | ------- | ----------- |
| **编译时多态**（静态多态） | 函数重载、模板 | 静态绑定（编译期决定） |
| **运行时多态**（动态多态） | 虚函数机制   | 动态绑定（运行期决定） |

动态多态的实现原理：在基类建立虚函数，在派生类中重新定义成员函数，也就是重写。

### 重写VS重载VS隐藏
* 重写（override）：分为两种，一种直接重写成员函数，一种重写虚函数。只有重写虚函数才体现多态性。
```c++
class Base {
public:
    void normal()            { cout << "Base::normal\n"; }   // ① 非虚
    virtual void polymorphic(){ cout << "Base::polymorphic\n"; } // ② 虚
};

class Derived : public Base {
public:
    void normal()            { cout << "Derived::normal\n"; }   // ① 普通重写（隐藏）
    void polymorphic() override { cout << "Derived::polymorphic\n"; } // ② 虚函数重写
};
```
* 重载（overload）：函数名相同，参数列表不同。
