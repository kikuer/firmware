// SPDX-License-Identifier: GPL-2.0
/* Teaching driver: explicit, bounded full-duplex SPI transfers on a spare bus. */
#include <linux/module.h>
#include <linux/spi/spi.h>
#include <linux/miscdevice.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include <linux/mutex.h>
#include <linux/kref.h>
#include <linux/slab.h>

#define LAB_MAX 256

struct lab_device {
	struct spi_device *spi;
	struct miscdevice misc;
	struct mutex lock; /* serializes transfers with remove */
	struct kref refs;
	bool removing;
};
struct lab_file {
	struct lab_device *dev;
	struct mutex lock; /* protects this file's received snapshot */
	u8 rx[LAB_MAX];
	size_t len;
};

static void lab_free(struct kref *ref)
{
	kfree(container_of(ref, struct lab_device, refs));
}
static int lab_open(struct inode *inode, struct file *file)
{
	struct miscdevice *misc = file->private_data;
	struct lab_device *dev = container_of(misc, struct lab_device, misc);
	struct lab_file *ctx = kzalloc(sizeof(*ctx), GFP_KERNEL);
	if (!ctx) return -ENOMEM;
	mutex_init(&ctx->lock);
	mutex_lock(&dev->lock);
	if (dev->removing) {
		mutex_unlock(&dev->lock);
		kfree(ctx);
		return -ENODEV;
	}
	kref_get(&dev->refs);
	mutex_unlock(&dev->lock);
	ctx->dev = dev;
	file->private_data = ctx;
	return nonseekable_open(inode, file);
}
static ssize_t lab_write(struct file *file, const char __user *buf, size_t n, loff_t *off)
{
	struct lab_file *ctx = file->private_data;
	struct lab_device *dev = ctx->dev;
	u8 *tx, *rx;
	int ret;
	if (!n || n > LAB_MAX) return -EMSGSIZE;
	tx = memdup_user(buf, n);
	if (IS_ERR(tx)) return PTR_ERR(tx);
	rx = kmalloc(n, GFP_KERNEL);
	if (!rx) { kfree(tx); return -ENOMEM; }
	mutex_lock(&ctx->lock);
	mutex_lock(&dev->lock);
	if (dev->removing) ret = -ENODEV;
	else {
		struct spi_transfer transfer = { .tx_buf = tx, .rx_buf = rx, .len = n };
		ret = spi_sync_transfer(dev->spi, &transfer, 1);
	}
	mutex_unlock(&dev->lock);
	if (!ret) { memcpy(ctx->rx, rx, n); ctx->len = n; *off = 0; }
	else { ctx->len = 0; *off = 0; }
	mutex_unlock(&ctx->lock);
	kfree(rx);
	kfree(tx);
	return ret ? ret : n;
}
static ssize_t lab_read(struct file *file, char __user *buf, size_t n, loff_t *off)
{
	struct lab_file *ctx = file->private_data;
	ssize_t ret;
	mutex_lock(&ctx->lock);
	ret = simple_read_from_buffer(buf, n, off, ctx->rx, ctx->len);
	mutex_unlock(&ctx->lock);
	return ret;
}
static int lab_release(struct inode *inode, struct file *file)
{
	struct lab_file *ctx = file->private_data;
	kref_put(&ctx->dev->refs, lab_free);
	kfree(ctx);
	return 0;
}
static const struct file_operations lab_fops = {
	.owner = THIS_MODULE, .open = lab_open, .read = lab_read,
	.write = lab_write, .release = lab_release, .llseek = no_llseek,
};
static int lab_probe(struct spi_device *spi)
{
	struct lab_device *dev = kzalloc(sizeof(*dev), GFP_KERNEL);
	int ret;
	if (!dev) return -ENOMEM;
	dev->spi = spi;
	mutex_init(&dev->lock);
	kref_init(&dev->refs);
	dev->misc.minor = MISC_DYNAMIC_MINOR;
	dev->misc.name = "atk_spi_loop"; /* one lab device at a time */
	dev->misc.fops = &lab_fops;
	dev->misc.parent = &spi->dev;
	dev->misc.mode = 0600;
	spi_set_drvdata(spi, dev);
	ret = misc_register(&dev->misc);
	if (ret) { spi_set_drvdata(spi, NULL); kref_put(&dev->refs, lab_free); }
	return ret;
}
static int lab_remove(struct spi_device *spi)
{
	struct lab_device *dev = spi_get_drvdata(spi);
	misc_deregister(&dev->misc);
	mutex_lock(&dev->lock);
	dev->removing = true;
	mutex_unlock(&dev->lock);
	spi_set_drvdata(spi, NULL);
	kref_put(&dev->refs, lab_free);
	return 0;
}
static const struct of_device_id lab_match[] = {
	{ .compatible = "learning,spi-loopback" }, { }
};
MODULE_DEVICE_TABLE(of, lab_match);
static struct spi_driver lab_driver = {
	.driver = { .name = "atk_spi_loop", .of_match_table = lab_match },
	.probe = lab_probe, .remove = lab_remove,
};
module_spi_driver(lab_driver);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Isolated SPI loopback learning driver");
