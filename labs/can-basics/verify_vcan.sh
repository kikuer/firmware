#!/bin/sh
set -eu

# 只有测试脚本接收 CMake 传入的程序路径，四个教学程序本身没有命令行参数。
can_tx_binary=$1
can_rx_binary=$2
can_node_binary=$3
can_ping_binary=$4
can_interface=vcan0
can_test_dir=$(mktemp -d /tmp/can-basics-check.XXXXXX)
can_node_pid=
can_capture_pid=

cleanup()
{
    if [ -n "$can_node_pid" ]; then
        kill "$can_node_pid" 2>/dev/null || true
        wait "$can_node_pid" 2>/dev/null || true
    fi
    if [ -n "$can_capture_pid" ]; then
        kill "$can_capture_pid" 2>/dev/null || true
        wait "$can_capture_pid" 2>/dev/null || true
    fi
    rm -rf -- "$can_test_dir"
}
trap cleanup EXIT
trap 'exit 130' INT TERM

ip link show dev "$can_interface" >/dev/null

# 使用 can_config.h 的默认配置：10 次往返，抓包为 10 请求加 10 应答。
timeout 6 candump -L -n 20 "$can_interface,321:C00007FF,322:C00007FF" > "$can_test_dir/capture.log" &
can_capture_pid=$!
"$can_node_binary" > "$can_test_dir/node.log" 2>&1 &
can_node_pid=$!
sleep 0.2
"$can_ping_binary" > "$can_test_dir/ping.log" 2>&1
grep -q 'SUMMARY expected=10 matched=10' "$can_test_dir/ping.log"
wait "$can_capture_pid"
can_capture_pid=
test "$(grep -c ' 321#' "$can_test_dir/capture.log")" -eq 10
test "$(grep -c ' 322#' "$can_test_dir/capture.log")" -eq 10
echo 'PASS request_reply_and_capture'

# 非法业务格式可以到达 socket，但节点不得回显。
timeout 1 candump -L "$can_interface,322:C00007FF" > "$can_test_dir/rejected.log" &
can_capture_pid=$!
sleep 0.2
cansend "$can_interface" 321#01
cansend "$can_interface" 321#0201EB0000080100
can_status=0
wait "$can_capture_pid" || can_status=$?
can_capture_pid=
test "$can_status" -eq 124
test ! -s "$can_test_dir/rejected.log"
test "$(grep -c '^Request rejected:' "$can_test_dir/node.log")" -eq 2
kill "$can_node_pid"
wait "$can_node_pid" 2>/dev/null || true
can_node_pid=
echo 'PASS malformed_requests_rejected'

# 回放前停止节点，比较去掉时间戳后的完整记录。
timeout 6 candump -L -n 20 "$can_interface,321:C00007FF,322:C00007FF" > "$can_test_dir/replay.log" &
can_capture_pid=$!
sleep 0.2
canplayer -I "$can_test_dir/capture.log" "$can_interface=$can_interface"
wait "$can_capture_pid"
can_capture_pid=
cut -d ' ' -f 2- "$can_test_dir/capture.log" > "$can_test_dir/capture.frames"
cut -d ' ' -f 2- "$can_test_dir/replay.log" > "$can_test_dir/replay.frames"
cmp "$can_test_dir/capture.frames" "$can_test_dir/replay.frames"
echo 'PASS capture_replay_payloads'

# 固定发送端应原样发送 5 次。
timeout 3 candump -L -n 5 "$can_interface,321:C00007FF" > "$can_test_dir/transmit.log" &
can_capture_pid=$!
sleep 0.2
"$can_tx_binary" > "$can_test_dir/tx.log" 2>&1
wait "$can_capture_pid"
can_capture_pid=
test "$(grep -c '^TX ' "$can_test_dir/tx.log")" -eq 5
test "$(grep -c ' 321#0101EB0000080100' "$can_test_dir/transmit.log")" -eq 5
echo 'PASS fixed_transmit_frames'

# 扩展帧、RTR、其他 ID 被过滤；空帧和负温度标准帧应正确接收。
timeout 2 "$can_rx_binary" > "$can_test_dir/filter.log" 2>&1 &
can_capture_pid=$!
sleep 0.2
cansend "$can_interface" 00000321#01
cansend "$can_interface" 321#R8
cansend "$can_interface" 320#01
cansend "$can_interface" 321#
cansend "$can_interface" 321#01019CFF00080100
can_status=0
wait "$can_capture_pid" || can_status=$?
can_capture_pid=
test "$can_status" -eq 124
test "$(grep -c '^RX ' "$can_test_dir/filter.log")" -eq 2
grep -Fq 'RX 321 [0]' "$can_test_dir/filter.log"
grep -q 'temperature=-10.0 adc=2048 request_no=1' "$can_test_dir/filter.log"
echo 'PASS standard_id_filter_empty_frame_and_signed_decode'

# 没有节点时，固定的 10 个请求均应超时，不能误把本机回环当应答。
can_status=0
"$can_ping_binary" > "$can_test_dir/timeout.log" 2>&1 || can_status=$?
test "$can_status" -eq 1
grep -q 'SUMMARY expected=10 matched=0' "$can_test_dir/timeout.log"
test "$(grep -c '^Reply timeout' "$can_test_dir/timeout.log")" -eq 10
echo 'PASS missing_reply_timeout'

# 接收进程必须能通过信号退出，并返回约定的状态码。
can_status=0
timeout --preserve-status 1 "$can_rx_binary" > "$can_test_dir/signal.log" 2>&1 || can_status=$?
test "$can_status" -eq 130
echo 'PASS signal_exit'
