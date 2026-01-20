1. 配置idf环境： . /home/kend/esp/v5.5.1/esp-idf/export.sh   （source env.sh 之后直接使用 idf.py build）
2. 清楚编译缓存：idf.py fullclean
3. 选择开发板：idf.py set-target esp32s3
4. 编译：idf.py build
5. 烧写：idf.py flash   idf.py -p /dev/ttyUSB0 flash
6. 看日志：idf.py monitor
7. 配置：idf.py menuconfig
8. 查看端口被占用
9. idf.py -p /dev/ttyUSB0 erase-flash  擦除flash