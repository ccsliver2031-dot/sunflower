import tkinter as tk
from tkinter import ttk, messagebox


def register():
    username = entry_user.get()
    password = entry_pwd.get()
    gender = gender_var.get()

    hobbies = []
    for name, var in hobby_vars.items():
        if var.get():
            hobbies.append(name)

    college = college_var.get()
    majors = listbox_major.curselection()
    selected_majors = [listbox_major.get(i) for i in majors]
    intro = text_intro.get("1.0", tk.END).strip()

    if not username or not password:
        messagebox.showwarning("提示", "用户名和密码不能为空")
        return

    info = f"""注册信息：
用户：{username}
密码：{password}
性别：{gender}
兴趣：{', '.join(hobbies)}
学院：{college}
专业：{', '.join(selected_majors)}
个人简介：{intro}
"""
    messagebox.showinfo("注册成功", info)


def reset():
    entry_user.delete(0, tk.END)
    entry_pwd.delete(0, tk.END)
    gender_var.set("男")

    for var in hobby_vars.values():
        var.set(False)

    college_var.set("数统学院")
    listbox_major.selection_clear(0, tk.END)
    text_intro.delete("1.0", tk.END)


root = tk.Tk()
root.title("用户注册")
root.geometry("500x470")
root.resizable(False, False)

# 用户
tk.Label(root, text="用户").place(x=10, y=20)
entry_user = tk.Entry(root)
entry_user.place(x=60, y=20, width=420)

# 密码
tk.Label(root, text="密码").place(x=10, y=50)
entry_pwd = tk.Entry(root, show="*")
entry_pwd.place(x=60, y=50, width=420)

# 性别
tk.Label(root, text="性别").place(x=10, y=80)
gender_var = tk.StringVar(value="男")
tk.Radiobutton(root, text="男", variable=gender_var, value="男").place(x=60, y=78)
tk.Radiobutton(root, text="女", variable=gender_var, value="女").place(x=280, y=78)

# 兴趣
tk.Label(root, text="兴趣").place(x=10, y=175)

hobby_names = ["C", "C++", "C#", "Java", "Javascript", "Python"]
hobby_vars = {}

for i, hobby in enumerate(hobby_names):
    var = tk.BooleanVar()
    hobby_vars[hobby] = var
    tk.Checkbutton(root, text=hobby, variable=var).place(x=60, y=105 + i * 23)

# 学院
tk.Label(root, text="学院").place(x=10, y=255)
college_var = tk.StringVar(value="数统学院")

combo_college = ttk.Combobox(
    root,
    textvariable=college_var,
    values=["数统学院", "物电学院", "计算机学院", "文学院", "外国语学院"],
    state="readonly"
)
combo_college.place(x=60, y=250, width=420)

# 专业
tk.Label(root, text="专业").place(x=10, y=310)

frame_list = tk.Frame(root)
frame_list.place(x=60, y=278, width=420, height=75)

scrollbar = tk.Scrollbar(frame_list)
scrollbar.pack(side=tk.RIGHT, fill=tk.Y)

listbox_major = tk.Listbox(
    frame_list,
    yscrollcommand=scrollbar.set,
    selectmode=tk.MULTIPLE
)
majors = ["数学", "物理", "化学", "电子", "计算机", "软件工程", "人工智能"]
for major in majors:
    listbox_major.insert(tk.END, major)

listbox_major.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)
scrollbar.config(command=listbox_major.yview)

# 个人简介
tk.Label(root, text="个人简介").place(x=10, y=395)
text_intro = tk.Text(root)
text_intro.place(x=60, y=360, width=420, height=80)

# 按钮
tk.Button(root, text="注册", command=register).place(x=60, y=448, width=210, height=25)
tk.Button(root, text="重置", command=reset).place(x=278, y=448, width=210, height=25)

root.mainloop()