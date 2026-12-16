# Передає ім'я середовища PlatformIO в CMake (src/CMakeLists.txt) через змінну оточення DEMO
import os
Import("env")
os.environ["DEMO"] = env["PIOENV"]
