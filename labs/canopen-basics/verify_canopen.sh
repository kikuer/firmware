#!/bin/sh
set -eu

# 测试脚本只接收 CMake 传入的程序路径，应用本身没有参数。
node_binary=$1
can_interface=vcan0
test_dir=$(mktemp -d /tmp/canopen-basics.XXXXXX)
node_pid=
capture_pid=
case_number=0

cleanup()
{
    if [ -n "$capture_pid" ]; then
        kill "$capture_pid" 2>/dev/null || true
        wait "$capture_pid" 2>/dev/null || true
    fi
    if [ -n "$node_pid" ]; then
        kill "$node_pid" 2>/dev/null || true
        wait "$node_pid" 2>/dev/null || true
    fi
    rm -rf -- "$test_dir"
}
trap cleanup EXIT
trap 'exit 130' INT TERM

start_capture()
{
    case_number=$((case_number + 1))
    frame_log=$test_dir/frames-$case_number.log
    expected_count=$2
    # 状态切换前可能先收到旧心跳，持续抓取直到出现目标帧。
    timeout 4 candump -L "$can_interface,$1:C00007FF" > "$frame_log" &
    capture_pid=$!
    sleep 0.1
}

expect_capture()
{
    attempt=0
    while [ "$attempt" -lt 35 ]; do
        matched_count=$(grep -Ec " $1$" "$frame_log" || true)
        if [ "$matched_count" -ge "$expected_count" ]; then
            kill "$capture_pid" 2>/dev/null || true
            wait "$capture_pid" 2>/dev/null || true
            capture_pid=
            return
        fi
        if ! kill -0 "$capture_pid" 2>/dev/null; then
            break
        fi
        sleep 0.1
        attempt=$((attempt + 1))
    done
    echo "FAIL expected_frame_missing expected=$1" >&2
    cat "$frame_log" >&2
    exit 1
}

expect_sdo()
{
    start_capture 581 1
    cansend "$can_interface" "$1"
    expect_capture "$2"
}

expect_silence()
{
    frame_log=$test_dir/silence.log
    timeout 0.35 candump -L "$can_interface,$1:C00007FF" > "$frame_log" &
    capture_pid=$!
    sleep 0.1
    if [ "$#" -gt 1 ]; then
        cansend "$can_interface" "$2"
    fi
    capture_status=0
    wait "$capture_pid" || capture_status=$?
    capture_pid=
    test "$capture_status" -eq 124
    if [ -s "$frame_log" ]; then
        echo "FAIL unexpected_traffic id=$1" >&2
        cat "$frame_log" >&2
        exit 1
    fi
}

ip link show dev "$can_interface" >/dev/null
# 执行前应停止自己的其他 Node-ID=1 实验进程；本脚本只结束自己创建的进程。
start_capture 701 1
"$node_binary" > "$test_dir/node.log" 2>&1 &
node_pid=$!
expect_capture '701#00'
start_capture 701 1
expect_capture '701#7F'
expect_silence 181
echo 'PASS bootup_preoperational_and_no_pdo'

expect_sdo '601#4000100000000000' '581#4300100000000000'
expect_sdo '601#4000200000000000' '581#4B002000EB000000'
expect_sdo '601#4001200000000000' '581#4B01200000080000'
expect_sdo '601#2F02200001000000' '581#6002200000000000'
expect_sdo '601#4002200000000000' '581#4F02200001000000'
expect_sdo '601#2B00200001000000' '581#8000200002000106'
expect_sdo '601#4099290000000000' '581#8099290000000206'
echo 'PASS sdo_upload_download_readonly_and_missing_object'

expect_sdo '601#2B171000F4010000' '581#6017100000000000'
expect_sdo '601#4017100000000000' '581#4B171000F4010000'
start_capture 701 3
expect_capture '701#7F'
head -n 3 "$frame_log" > "$test_dir/heartbeat.log"
awk '{ gsub(/[()]/,"",$1); if (NR > 1 && ($1-last < 0.2 || $1-last > 0.9)) exit 1; last=$1 } END { if (NR != 3) exit 1 }' "$test_dir/heartbeat.log"
echo 'PASS heartbeat_period_changed_to_500ms'

start_capture 181 1
cansend "$can_interface" 000#0101
expect_capture '181#EB000008'
cansend "$can_interface" 201#00
sleep 0.1
expect_sdo '601#4002200000000000' '581#4F02200000000000'
echo 'PASS operational_tpdo_and_rpdo_led'

cansend "$can_interface" 000#8001
sleep 0.1
expect_silence 181
start_capture 701 1
cansend "$can_interface" 000#0201
expect_capture '701#04'
expect_silence 181
expect_silence 581 '601#4000100000000000'
echo 'PASS preoperational_and_stopped_service_gating'

start_capture 181 1
cansend "$can_interface" 000#0101
expect_capture '181#EB000008'
# 预操作时配置同步 TPDO，运行后只有 SYNC 才触发发送。
cansend "$can_interface" 000#8001
expect_sdo '601#23001801810100C0' '581#6000180100000000'
expect_sdo '601#2F00180201000000' '581#6000180200000000'
expect_sdo '601#2B00180500000000' '581#6000180500000000'
expect_sdo '601#2300180181010040' '581#6000180100000000'
cansend "$can_interface" 000#0101
sleep 0.1
expect_silence 181
start_capture 181 1
cansend "$can_interface" 080#
expect_capture '181#EB000008'
echo 'PASS sync_driven_tpdo'
expect_sdo '601#2F02200001000000' '581#6002200000000000'
start_capture 701 1
cansend "$can_interface" 000#8201
expect_capture '701#00'
expect_sdo '601#4017100000000000' '581#4B171000E8030000'
expect_sdo '601#4002200000000000' '581#4F02200001000000'
expect_silence 181
start_capture 701 1
cansend "$can_interface" 000#8101
expect_capture '701#00'
expect_sdo '601#4002200000000000' '581#4F02200000000000'
echo 'PASS communication_reset_preserves_application_and_node_reset_restores_it'

kill -TERM "$node_pid"
node_status=0
wait "$node_pid" || node_status=$?
node_pid=
test "$node_status" -eq 130
echo 'PASS signal_exit'
