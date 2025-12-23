# 原理
三个指针：
- Myfist指向数组的起始位置
- Mylast指向最后一个构造元素的下一位置
- Myend指向已分配的内存的最后一个位置

大小：size=_Mylast - _Myfirst；
容量：capacity=_Myend - _Myfirst；

# 创建
vector的本质是类模板。通过模板参量来确定vector的元素类型。
```c++
vector<int> arr1;								//一个空数组
vector<int> arr2 {1, 2, 3, 4, 5};				//包含1、2、3、4、5五个变量
vector<int> arr3(4);							//开辟4个空间，值默认为0
vector<int> arr4(5, 3);							//5个,初始值值为3的数组
vector<int> arr5(arr4);							//将arr4的所有值复制进去
vector<int> arr6(arr4.begin(), arr4.end());		//将arr4的值从头-->到尾复制
vector<int> arr7(arr4.rbegin(), arr4.rend());	//将arr4的值从尾-->到头复制
```

## 迭代器iterator
| 名字 | 类型 |
| ---- | ---- |
| begin() | 返回指向第一个元素的迭代器 |
| end() | 返回指向最后一个元素的下一个位置的迭代器 |
| rbegin() | 逆序，返回指向最后一个元素的迭代器 |
| rend() | 逆序，返回指向第一个元素的下一个位置的迭代器 |
| cbegin() | 返回指向第一个元素的常量迭代器，只能读取，不能修改 |
| cend() | 返回指向最后一个元素的下一个位置的常量迭代器，只能读取，不能修改 |

```c++
//迭代器：vector<int>::iterator
for (vector<int>::iterator it = arr.begin(); it != arr.end(); it++)
{
    cout << *it << endl;
}
//迭代器：vector<int>::reverse_iterator
for (vector<int>::reverse_iterator it = arr.rbegin(); it != arr.rend(); it++)
{
    cout << *it << endl;
}

//下标访问
for (int i = 0; i < arr.size(); i++)
{
	cout << arr[i] << endl;
}
```


## 容量
| 名字 | 类型 |
| ---- | ---- |
| size() | 返回当前元素的数量 |
| capacity() | 返回当前容器的容量 |
| empty() | 返回当前容器是否为空 |
| max_size() | 返回当前容器支持的最大容量 |
| resize(n) | 调整容器的大小为n，如果n小于当前容器的大小，则删除多余的元素，如果n大于当前容器的大小，则在尾部添加n-size()个元素，即修改Mylast |
| reserve(n) | 调整容器的容量为n，如果n小于当前容器的容量，则不做任何操作，如果n大于当前容器的容量，则重新分配内存，并将数据复制到新内存中，即修改Myend |

## Element access元素访问
| 名字 | 类型 |
| ---- | ---- |
| operator[] | vector可以和数组一样用[]访问元素 |
| at(i) | 返回第i个元素，如果i越界，则抛出out_of_range异常 |
| front() | 返回第一个元素 |
| back() | 返回最后一个元素 |
| data() | 返回指向第一个元素的指针 |

## 修改
| 名字 | 类型 |
| ---- | ---- |
| push_back(x) | 在尾部添加一个元素 |
| pop_back() | 删除最后一个元素 |
| insert | 在指定位置插入元素 |
| erase | 删除指定位置的元素 |
| clear() | 清空容器 |

```c++
arr.insert(arr.begin(), 10); //在头部（指定位置）插入10
arr.insert(arr.begin(), 3, 10); //在头部（指定位置）插入3个10
arr.insert(arr.begin(), arr2.begin(), arr2.end()); //在头部（指定位置）插入arr2的所有元素
```
