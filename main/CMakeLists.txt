idf_component_register(
        SRCS "camera_setting.c"
        "main.cpp"
        INCLUDE_DIRS "."
        PRIV_REQUIRES esp-dl
        )
# 添加下面这行，专门关掉格式化检查，否则你永远编不过去
target_compile_options(${COMPONENT_LIB} PRIVATE "-Wno-format")