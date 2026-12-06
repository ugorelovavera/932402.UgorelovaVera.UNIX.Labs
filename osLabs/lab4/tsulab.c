#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/workqueue.h>
#include <linux/delay.h>
#include <linux/random.h>

#define MAX_WORKS 5

struct lab_work {
    struct work_struct work;
    unsigned int id;
    unsigned int stages;
    unsigned int completed;
};

static struct workqueue_struct *queue;
static struct lab_work works[MAX_WORKS];

static void lab_work_handler(struct work_struct *work)
{
    struct lab_work *item;
    unsigned int stage;

    item = container_of(work, struct lab_work, work);
    pr_info("tsulab: work %u started (%u stages)\n",
            item->id, item->stages);

    for (stage = 0; stage < item->stages; ++stage) {
        pr_info("tsulab: work %u: stage %u/%u\n",
                item->id, stage + 1, item->stages);
        msleep(1000);
        item->completed = stage + 1;
    }

    pr_info("tsulab: work %u finished\n", item->id);
}

static int __init tsulab_init(void)
{
    unsigned int i;

    pr_info("tsulab: Welcome to the Tomsk State University\n");

    queue = alloc_workqueue("tsulab_queue", WQ_UNBOUND, 2);
    if (!queue) {
        pr_err("tsulab: failed to alloc workqueue\n");
        return -ENOMEM;
    }

    for (i = 0; i < MAX_WORKS; ++i) {
        works[i].id = i + 1;
        works[i].stages = 2 + get_random_u32_below(3);
        works[i].completed = 0;

        INIT_WORK(&works[i].work, lab_work_handler);

        if (!queue_work(queue, &works[i].work))
            pr_warn("tsulab: work %u already queued\n", works[i].id);
    }
    return 0;
}

static void __exit tsulab_exit(void)
{
    unsigned int i;
    flush_workqueue(queue);
    destroy_workqueue(queue);
    for (i = 0; i < MAX_WORKS; ++i) {
        pr_info("tsulab: work %u done, completed=%u/%u\n",
                works[i].id, works[i].completed, works[i].stages);
    }

    pr_info("tsulab: Tomsk State University forever!\n");
}

module_init(tsulab_init);
module_exit(tsulab_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("TSU lab4: workqueue simple variant");