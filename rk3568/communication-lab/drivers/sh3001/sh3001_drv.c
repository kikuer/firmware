/*
 * sh3001_drv.c
 *
 * RK3568 + SH3001 独立 I2C 驱动示例
 *
 * 功能：
 *   1. 通过 I2C 读取 SH3001 芯片 ID（寄存器 0x0F，预期 0x61）；
 *   2. 从陀螺仪数据寄存器 0x06 连续读取 6 字节，解析 XYZ 原始值；
 *   3. 注册 misc 字符设备，提供 /dev/sh3001；
 *   4. 用户态通过 open/read/close 读取一份 XYZ 数据快照。
 *
 * 用户态测试：
 *   cat /dev/sh3001
 *   输出示例：X=25 Y=10 Z=60
 *
 * 注意：
 *   - compatible 使用你当前设备树中的 "sh3001_gyro"。
 *   - Linux 驱动注册名称仍为 "my_sh3001"，两者职责不同。
 *   - 本驱动只读取原始寄存器值，不做量程/单位换算、零偏校准、
 *     坐标变换，也不负责配置传感器工作模式和采样率。
 *   - 先只绑定陀螺仪客户端 5-0036-1。不要让两个驱动同时访问
 *     同一颗 SH3001 的寄存器。
 */

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/i2c.h>
#include <linux/of.h>
#include <linux/fs.h>
#include <linux/miscdevice.h>
#include <linux/uaccess.h>
#include <linux/slab.h>
#include <linux/mutex.h>
#include <linux/kref.h>

#define SH3001_GYRO_XL_REG       0x06
#define SH3001_CHIP_ID_REG       0x0F
#define SH3001_CHIP_ID_VALUE     0x61

/*
 * 设备级结构体：一个 I2C client 对应一个 sh3001_data。
 *
 * client：I2C 设备对象，包含设备地址和所属 adapter。
 * miscdev：注册 /dev/sh3001 的 misc 字符设备对象。
 * ref：引用计数，避免设备解绑时释放仍被打开文件使用的结构体。
 * lock：保护 removing 状态和 I2C 访问。
 * removing：设备正在解绑，禁止继续访问硬件。
 */
struct sh3001_data {
    struct i2c_client *client;
    struct miscdevice miscdev;
    struct kref ref;
    struct mutex lock;
    bool removing;
};

/*
 * 文件级结构体：每次 open() 都单独分配一个。
 *
 * data：关联的设备级对象。
 * buf/len：本次打开所采集的 XYZ 文本快照。
 * sampled：是否已经采集过数据。
 *
 * 分开保存的好处：如果用户态分多次 read() 才读完，后续读取仍然
 * 来自同一份快照，不会出现数据前后不一致。
 */
struct sh3001_file {
    struct sh3001_data *data;
    struct mutex snapshot_lock; /* 同一文件描述符的并发 read 使用同一个快照 */
    char buf[64];
    size_t len;
    bool sampled;
};

/* 设备引用计数归零时释放设备级结构体。 */
static void sh3001_data_release(struct kref *ref)
{
    struct sh3001_data *data;

    data = container_of(ref, struct sh3001_data, ref);
    kfree(data);
}

/*
 * 连续读取 SH3001 寄存器。
 *
 * 第一条 I2C message：写入寄存器地址；
 * 第二条 I2C message：Repeated START 后读取 len 字节。
 *
 * i2c_transfer() 返回成功完成的 message 数量。本次要求两条都完成。
 */
static int sh3001_read_regs(struct i2c_client *client,
                            u8 reg, u8 len, u8 *buf)
{
    struct i2c_msg msgs[2];
    int ret;

    msgs[0].addr = client->addr;
    msgs[0].flags = 0;          /* 写 */
    msgs[0].len = 1;
    msgs[0].buf = &reg;

    msgs[1].addr = client->addr;
    msgs[1].flags = I2C_M_RD;   /* 读 */
    msgs[1].len = len;
    msgs[1].buf = buf;

    ret = i2c_transfer(client->adapter, msgs, 2);

    if (ret == 2)
        return 0;

    if (ret < 0)
        return ret;

    return -EIO;
}

/*
 * 读取陀螺仪 XYZ 原始值。
 *
 * 0x06 起连续读取 6 字节：
 *   buf[0]/buf[1]：X 低字节/高字节
 *   buf[2]/buf[3]：Y 低字节/高字节
 *   buf[4]/buf[5]：Z 低字节/高字节
 *
 * 组合为有符号 16 位数。这里返回的是原始计数值，不是物理单位。
 */
static int sh3001_read_xyz(struct i2c_client *client,
                           s16 *x, s16 *y, s16 *z)
{
    u8 buf[6] = { 0 };
    int ret;

    ret = sh3001_read_regs(client, SH3001_GYRO_XL_REG,
                           sizeof(buf), buf);
    if (ret < 0)
        return ret;

    *x = (s16)(((u16)buf[1] << 8) | (u16)buf[0]);
    *y = (s16)(((u16)buf[3] << 8) | (u16)buf[2]);
    *z = (s16)(((u16)buf[5] << 8) | (u16)buf[4]);

    return 0;
}

/*
 * open()：
 * miscdevice 框架调用本函数时，file->private_data 初始指向 miscdevice。
 * container_of() 根据成员地址找回外层 sh3001_data。
 *
 * 然后为本次打开分配独立的 sh3001_file，并将其保存到
 * file->private_data，供 read()/release() 使用。
 */
static int sh3001_chr_open(struct inode *inode, struct file *file)
{
    struct miscdevice *miscdev;
    struct sh3001_data *data;
    struct sh3001_file *ctx;

    miscdev = file->private_data;
    data = container_of(miscdev, struct sh3001_data, miscdev);

    ctx = kzalloc(sizeof(*ctx), GFP_KERNEL);
    if (!ctx)
        return -ENOMEM;
    mutex_init(&ctx->snapshot_lock);

    /* 与 remove() 使用同一把锁，避免设备解绑与 open() 竞争。 */
    mutex_lock(&data->lock);

    if (data->removing) {
        mutex_unlock(&data->lock);
        kfree(ctx);
        return -ENODEV;
    }

    kref_get(&data->ref);
    mutex_unlock(&data->lock);

    ctx->data = data;
    file->private_data = ctx;

    return 0;
}

/*
 * read()：
 * 第一次 read() 时读取一次硬件并生成文本快照；
 * 后续 read() 使用同一份快照，由 simple_read_from_buffer() 管理偏移量。
 *
 * 每次重新 open() 都会创建新的文件上下文，因此会重新采样。
 */
static ssize_t sh3001_chr_read(struct file *file,
                               char __user *buf,
                               size_t count,
                               loff_t *ppos)
{
    struct sh3001_file *ctx;
    struct sh3001_data *data;
    s16 x, y, z;
    int ret;

    if (count == 0)
        return 0;

    ctx = file->private_data;
    if (!ctx || !ctx->data)
        return -ENODEV;

    data = ctx->data;

    mutex_lock(&ctx->snapshot_lock);

    if (!ctx->sampled) {
        /* 锁住设备状态和 I2C 访问，remove() 也会使用这把锁。 */
        mutex_lock(&data->lock);

        if (data->removing) {
            mutex_unlock(&data->lock);
            ret = -ENODEV;
            goto out;
        }

        ret = sh3001_read_xyz(data->client, &x, &y, &z);

        mutex_unlock(&data->lock);

        if (ret < 0)
            goto out;

        ctx->len = scnprintf(ctx->buf, sizeof(ctx->buf),
                             "X=%d Y=%d Z=%d\n",
                             (int)x, (int)y, (int)z);
        ctx->sampled = true;
    }

    ret = simple_read_from_buffer(buf, count, ppos, ctx->buf, ctx->len);
out:
    mutex_unlock(&ctx->snapshot_lock);
    return ret;
}

/*
 * release()：
 * close() 时释放本次 open() 分配的文件上下文，并减少设备引用计数。
 * 如果设备已经解绑，最后一个文件关闭后才会真正释放设备结构体。
 */
static int sh3001_chr_release(struct inode *inode, struct file *file)
{
    struct sh3001_file *ctx;
    struct sh3001_data *data;

    ctx = file->private_data;
    if (!ctx)
        return 0;

    data = ctx->data;
    kfree(ctx);

    kref_put(&data->ref, sh3001_data_release);

    return 0;
}

/* 将用户态 open/read/close 对应到本驱动的回调函数。 */
static const struct file_operations sh3001_fops = {
    .owner   = THIS_MODULE,
    .open    = sh3001_chr_open,
    .read    = sh3001_chr_read,
    .release = sh3001_chr_release,
    .llseek  = no_llseek,
};

/*
 * probe()：
 *   1. 分配并初始化设备结构体；
 *   2. 读取 CHIP_ID(0x0F)，期望值为 0x61；
 *   3. 注册 misc 字符设备，通常生成 /dev/sh3001。
 *
 * probe() 不做持续采样；XYZ 读取发生在用户态 read() 时。
 */
static int sh3001_probe(struct i2c_client *client,
                        const struct i2c_device_id *id)
{
    struct sh3001_data *data;
    int chip_id;
    int ret;

    data = kzalloc(sizeof(*data), GFP_KERNEL);
    if (!data)
        return -ENOMEM;

    data->client = client;
    mutex_init(&data->lock);
    kref_init(&data->ref);

    i2c_set_clientdata(client, data);

    chip_id = i2c_smbus_read_byte_data(client, SH3001_CHIP_ID_REG);
    if (chip_id < 0) {
        dev_err(&client->dev, "Failed to read chip ID: %d\n", chip_id);
        ret = chip_id;
        goto err_put;
    }

    dev_info(&client->dev, "SH3001 chip ID = 0x%02x\n", chip_id);

    if (chip_id != SH3001_CHIP_ID_VALUE) {
        dev_err(&client->dev,
                "Unexpected chip ID: 0x%02x, expected 0x%02x\n",
                chip_id, SH3001_CHIP_ID_VALUE);
        ret = -ENODEV;
        goto err_put;
    }

    data->miscdev.minor = MISC_DYNAMIC_MINOR;
    data->miscdev.name = "sh3001";
    data->miscdev.fops = &sh3001_fops;
    data->miscdev.parent = &client->dev;
    data->miscdev.mode = 0444;

    ret = misc_register(&data->miscdev);
    if (ret) {
        dev_err(&client->dev, "misc_register failed: %d\n", ret);
        goto err_put;
    }

    dev_info(&client->dev,
             "SH3001 character device registered: /dev/sh3001\n");

    return 0;

err_put:
    i2c_set_clientdata(client, NULL);
    kref_put(&data->ref, sh3001_data_release);
    return ret;
}

/*
 * remove()：
 *   1. 注销字符设备，阻止新的 open()；
 *   2. 标记 removing，阻止已有文件继续访问硬件；
 *   3. 清除 clientdata；
 *   4. 释放 probe() 持有的设备引用。
 *
 * 若仍有文件打开，设备结构体会在最后一次 close() 后释放。
 */
static int sh3001_remove(struct i2c_client *client)
{
    struct sh3001_data *data;

    data = i2c_get_clientdata(client);
    if (!data)
        return 0;

    misc_deregister(&data->miscdev);

    mutex_lock(&data->lock);
    data->removing = true;
    mutex_unlock(&data->lock);

    i2c_set_clientdata(client, NULL);
    kref_put(&data->ref, sh3001_data_release);

    dev_info(&client->dev, "SH3001 character device removed\n");

    return 0;
}

/* 设备树中的 compatible 为 sh3001_gyro。 */
static const struct of_device_id sh3001_of_match[] = {
    { .compatible = "sh3001_gyro" },
    { }
};
MODULE_DEVICE_TABLE(of, sh3001_of_match);

/* 非设备树方式创建 I2C 设备时使用的传统 I2C ID 表。 */
static const struct i2c_device_id sh3001_id[] = {
    { "sh3001_gyro", 0 },
    { }
};
MODULE_DEVICE_TABLE(i2c, sh3001_id);

/* .driver.name 是驱动注册名称，不要求与设备树 compatible 相同。 */
static struct i2c_driver sh3001_driver = {
    .driver = {
        .name = "my_sh3001",
        .of_match_table = sh3001_of_match,
    },
    .probe = sh3001_probe,
    .remove = sh3001_remove,
    .id_table = sh3001_id,
};

module_i2c_driver(sh3001_driver);

MODULE_AUTHOR("RK3568 Learning");
MODULE_DESCRIPTION("Standalone SH3001 I2C and misc character driver");
MODULE_LICENSE("GPL");
