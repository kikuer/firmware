#!/bin/sh
set -eu

print_usage()
{
    printf '%s\n' 'Usage: sudo sh setup_vcan.sh [vcan0 [module_file]]'
    printf '%s\n' 'Restore a missing matching vcan module and prepare a virtual CAN interface.'
}

if [ "$#" -eq 1 ] && [ "$1" = '--help' ]; then
    print_usage
    exit 0
fi
if [ "$#" -gt 2 ]; then
    print_usage >&2
    exit 2
fi

can_interface=${1:-vcan0}
can_kernel_release=$(uname -r)
can_module_file=${2:-/users/ems/can-learning/modules/$can_kernel_release/vcan.ko}

# 仅允许虚拟实验接口名称，避免误操作已有物理 CAN 接口。
case "$can_interface" in
    vcan*) ;;
    *) printf '%s\n' 'Interface name must start with vcan.' >&2; exit 2 ;;
esac
case "$can_interface" in
    *[!a-zA-Z0-9_]*) printf '%s\n' 'Invalid interface name.' >&2; exit 2 ;;
esac
if [ "${#can_interface}" -gt 15 ]; then
    printf '%s\n' 'Interface name is too long.' >&2
    exit 2
fi
if [ "$(id -u)" -ne 0 ]; then
    printf '%s\n' 'Root privileges are required. Run this script with sudo.' >&2
    exit 1
fi

if [ ! -d /sys/module/vcan ]; then
    if ! modinfo vcan >/dev/null 2>&1; then
        # 系统模块目录中的文件缺失时，从持久目录恢复同版本构建产物。
        if [ ! -r "$can_module_file" ]; then
            printf 'Matching module is missing: %s\n' "$can_module_file" >&2
            printf 'Build vcan for kernel %s before running this script.\n' "$can_kernel_release" >&2
            exit 1
        fi
        can_module_release=$(modinfo -F vermagic "$can_module_file" | awk '{print $1}')
        if [ "$can_module_release" != "$can_kernel_release" ]; then
            printf 'Kernel version mismatch: running=%s module=%s\n' "$can_kernel_release" "$can_module_release" >&2
            exit 1
        fi
        can_module_target=/lib/modules/$can_kernel_release/extra/vcan.ko
        install -D -m 0644 "$can_module_file" "$can_module_target"
        depmod -a "$can_kernel_release"
        printf 'Restored module: %s\n' "$can_module_target"
    fi
    # 使用正常加载流程，由内核继续校验符号版本等兼容性。
    modprobe vcan
fi

if ip link show dev "$can_interface" >/dev/null 2>&1; then
    # 接口存在时先检查类型，再启用，确保脚本可重复执行。
    if ! ip -details link show dev "$can_interface" | grep -Eq '^[[:space:]]+vcan([[:space:]]|$)'; then
        printf 'Existing interface is not vcan: %s\n' "$can_interface" >&2
        exit 1
    fi
else
    ip link add dev "$can_interface" type vcan
fi
ip link set dev "$can_interface" up
ip -details -statistics link show dev "$can_interface"
