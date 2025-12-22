## 多继承
多继承下，派生类可以从两个或者更多个基类中继承同名的成员，然而在这种情况下，直接访问是二义的（不知道访问的具体是哪一个成员），将导致编译时刻错误。通过指定成员名，来限定域，消除二义性。

```c++
class A {
public:
void z();
};

class B {
public:
void z();
void x();
};

class C : public A, public B {
public:
void x();
void y();
};

int main(){
    C c1;
    // c1.z();    产生二义性问题，访问A中的 z()? 还是 B中的 z() ?
    c1.A::z();
    c1.B::z();
}
```