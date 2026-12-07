# Використовується тільки середовищами ESP-IDF (framework = espidf).
# build_src_filter з ESP-IDF не працює, тому файли для збірки вибираються тут:
# береться папка src/<назва env>. Назву env отримуємо з імені sdkconfig.<env>,
# яке PlatformIO передає в CMake.
idf_build_get_property(sdkconfig_path SDKCONFIG)
get_filename_component(pio_env "${sdkconfig_path}" LAST_EXT)
string(SUBSTRING "${pio_env}" 1 -1 pio_env)

FILE(GLOB_RECURSE app_sources ${CMAKE_SOURCE_DIR}/src/${pio_env}/*.c)

idf_component_register(SRCS ${app_sources})
