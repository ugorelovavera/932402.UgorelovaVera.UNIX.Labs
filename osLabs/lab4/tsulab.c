#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/workqueue.h>
#include <linux/delay.h>
#include <linux/random.h>
#include <linux/proc_fs.h>
#include <linux/uaccess.h>
#include <linux/version.h>
#include <linux/list.h>
#include <linux/mutex.h>
#include <linux/slab.h>

struct lab_work {
    struct work_struct work;
    struct list_head node;
    unsigned int id;
    unsigned int stages;
    unsigned int completed;
    bool cancelled;
};

static struct workqueue_struct *queue;
static struct proc_dir_entry *proc_file;
static LIST_HEAD(work_list);
static DEFINE_MUTEX(work_list_mutex);
static atomic_t next_id = ATOMIC_INIT(1);

static void lab_work_handler(struct work_struct *work)
{
    struct lab_work *item = container_of(work, struct lab_work, work);
    unsigned int stage;

    pr_info("tsulab: work %u started (%u stages)\n",
            item->id, item->stages);

    for (stage = 0; stage < item->stages; ++stage) {
        if (READ_ONCE(item->cancelled)) {
            pr_info("tsulab: work %u cancelled at stage %u/%u\n",
                    item->id, stage, item->stages);
            return;
        }

        pr_info("tsulab: work %u: stage %u/%u\n",
                item->id, stage + 1, item->stages);
        msleep(1000);

        mutex_lock(&work_list_mutex);
        item->completed = stage + 1;
        mutex_unlock(&work_list_mutex);
    }

    pr_info("tsulab: work %u finished\n", item->id);
}

static void start_work(unsigned int stages)
{
    struct lab_work *item = kmalloc(sizeof(*item), GFP_KERNEL);
    if (!item) {
        pr_err("tsulab: kmalloc failed\n");
        return;
    }

    item->id = atomic_inc_return(&next_id) - 1;
    item->stages = stages;
    item->completed = 0;
    item->cancelled = false;
    INIT_WORK(&item->work, lab_work_handler);

    mutex_lock(&work_list_mutex);
    list_add_tail(&item->node, &work_list);
    mutex_unlock(&work_list_mutex);

    queue_work(queue, &item->work);
}

static ssize_t procfile_read(struct file *file, char __user *buffer,
                             size_t buffer_length, loff_t *offset)
{
    struct lab_work *item;
    char *kbuf;
    size_t len = 0;
    ssize_t ret;

    if (*offset != 0)
        return 0;

    kbuf = kmalloc(4096, GFP_KERNEL);
    if (!kbuf)
        return -ENOMEM;

    mutex_lock(&work_list_mutex);
    list_for_each_entry(item, &work_list, node) {
        len += scnprintf(kbuf + len, 4096 - len,
                         "id=%u stages=%u completed=%u cancelled=%d\n",
                         item->id, item->stages, item->completed,
                         item->cancelled);
    }
    mutex_unlock(&work_list_mutex);   
    if (len > buffer_length)
        len = buffer_length;

    ret = copy_to_user(buffer, kbuf, len);
    kfree(kbuf);
    if (ret)
        return -EFAULT;

    *offset += len;
    return len;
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
    unsigned int i;

    pr_info("tsulab: Welcome to the Tomsk State University\n");

    queue = alloc_workqueue("tsulab_queue", WQ_UNBOUND, 2);
    if (!queue)
        return -ENOMEM;

    proc_file = proc_create("tsulab", 0444, NULL, &proc_file_ops);
    if (!proc_file) {
        destroy_workqueue(queue);
        return -ENOMEM;
    }

    for (i = 0; i < 5; ++i)
        start_work(2 + get_random_u32_below(3));

    return 0;
}

static void __exit tsulab_exit(void)
{
    struct lab_work *item, *tmp;
    unsigned int done = 0, cancelled = 0;

    proc_remove(proc_file);

    flush_workqueue(queue);
    destroy_workqueue(queue);

    mutex_lock(&work_list_mutex);
    list_for_each_entry_safe(item, tmp, &work_list, node) {
        if (item->cancelled)
            cancelled++;
        else
            done++;
        pr_info("tsulab: work %u %s, completed=%u/%u\n",
                item->id, item->cancelled ? "cancelled" : "done",
                item->completed, item->stages);
        list_del(&item->node);
        kfree(item);
    }
    mutex_unlock(&work_list_mutex);

    pr_info("tsulab: exit: %u done, %u cancelled\n", done, cancelled);
    pr_info("tsulab: Tomsk State University forever!\n");
}

module_init(tsulab_init);
module_exit(tsulab_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("TSU lab4: workqueue berserk mode (status only)");