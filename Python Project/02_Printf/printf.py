print("--- 简易连续计算器 ---")
print("输入字母 q 退出计算")

# 1. 在循环开始前，先接收第一个“基准数字”
# 我们直接把它变成数字类型，存入 result 这个盒子里
current_result_str = input("请输入第 1 个数字: ")
result = float(current_result_str)

# 2. 开启无限循环，不断在 result 的基础上进行计算
while True:
    print("\n当前结果是:", result)

    # 问你要对当前结果做什么操作
    operation = input("请输入下一步的运算符 (+, -, *, /) 或 q 退出: ")

    if operation == 'q':
        print("计算器已关闭。")
        break

    # 接收下一个数字
    next_num_str = input("请输入下一个数字: ")
    next_num = float(next_num_str)

    # 3. 核心计算逻辑：更新 result 的值
    if operation == '+':
        result = result + next_num  # 把旧结果加上新数字，存回 result 盒子里

    elif operation == '-':
        result = result - next_num

    elif operation == '*':
        result = result * next_num

    elif operation == '/':
        if next_num == 0:
            print("错误：除数不能为 0！本次操作作废。")
        else:
            result = result / next_num

    else:
        print("未知的运算符，请重新输入。")