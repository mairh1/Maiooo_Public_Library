# RGB 灯库宿主机测试构建
#   make test      默认裁剪配置（STATIC/BREATHE/RAINBOW，CTRL 关闭）
#   make test-all  全特效 + CTRL
#   make clean
# 面向 Linux / macOS / WSL 等 POSIX 宿主机；Windows 原生请自行改用 .exe 路径。

CC       ?= gcc
CFLAGS   ?= -std=c99 -Wall -Wextra -Wpedantic -O2
CPPFLAGS ?= -I.

ALL_EFFECTS := -DRGBLED_ENABLE_CTRL=1 \
               -DRGBLED_ENABLE_EFFECT_WIPE=1 \
               -DRGBLED_ENABLE_EFFECT_CHASE=1 \
               -DRGBLED_ENABLE_EFFECT_THEATER=1 \
               -DRGBLED_ENABLE_EFFECT_SCANNER=1 \
               -DRGBLED_ENABLE_EFFECT_COMET=1 \
               -DRGBLED_ENABLE_EFFECT_TWINKLE=1 \
               -DRGBLED_ENABLE_EFFECT_TWINKLE_FADE=1 \
               -DRGBLED_ENABLE_EFFECT_BLINK=1 \
               -DRGBLED_ENABLE_EFFECT_STROBE=1 \
               -DRGBLED_ENABLE_EFFECT_RUNNING=1 \
               -DRGBLED_ENABLE_EFFECT_GRADIENT=1 \
               -DRGBLED_ENABLE_EFFECT_FADE=1 \
               -DRGBLED_ENABLE_EFFECT_FIRE=1 \
               -DRGBLED_ENABLE_EFFECT_RAINBOW_CHASE=1

SRC := rgbled.c rgbled_effects.c rgbled_ctrl.c test/test_rgbled.c
BIN := test_rgbled

.PHONY: test test-all clean

test:
	$(CC) $(CFLAGS) $(CPPFLAGS) $(SRC) -o $(BIN)
	./$(BIN)

test-all:
	$(CC) $(CFLAGS) $(CPPFLAGS) $(ALL_EFFECTS) $(SRC) -o $(BIN)
	./$(BIN)

clean:
	rm -f $(BIN)