#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/printk.h>
#include <linux/proc_fs.h>
#include <linux/uaccess.h>
#include <linux/version.h>
#include <linux/time.h>
#include <linux/jiffies.h>
#include <linux/rtc.h>

static struct proc_dir_entry *proc_file;

static ssize_t procfile_read(struct file *file, char __user *buffer,
                             size_t buffer_length, loff_t *offset)
{
    char message[128];
    size_t length;
    time64_t now, target;
    struct tm tm_target = {0};
    struct tm tm_now;
    long long diff;

    if (*offset != 0)
        return 0;

    tm_target.tm_year = 2026 - 1900;
    tm_target.tm_mon  = 12 - 1;
    tm_target.tm_mday = 29;
    target = mktime64(tm_target.tm_year + 1900,
                      tm_target.tm_mon + 1,
                      tm_target.tm_mday, 0, 0, 0);

    now = ktime_get_real_seconds();
    time64_to_tm(now, 0, &tm_now);
    diff = (long long)(target - now);
    if (diff < 0)
        diff = 0;

    length = scnprintf(message, sizeof(message),
                       "Seconds until session: %lld\n", diff);

    if (length > buffer_length)
        length = buffer_length;

    if (copy_to_user(buffer, message, length))
        return -EFAULT;

    *offset += length;
    return length;
}

#if LINUX_VERSION_CODE >= KERNEL_VERSION(5, 6, 0)
static const struct proc_ops proc_file_ops = {
    .proc_read = procfile_read,
};
#else
static const struct file_operations proc_file_ops = {
    .read = procfile_read,
};
#endif

static int __init tsulab_init(void)
{
    pr_info("Welcome to the Tomsk State University\n");

    proc_file = proc_create("tsulab", 0644, NULL, &proc_file_ops);
    if (!proc_file)
        return -ENOMEM;

    return 0;
}
static void __exit tsulab_exit(void)
{
    proc_remove(proc_file);
    pr_info("Tomsk State University forever!\n");
}

module_init(tsulab_init);
module_exit(tsulab_exit);
MODULE_LICENSE("GPL");