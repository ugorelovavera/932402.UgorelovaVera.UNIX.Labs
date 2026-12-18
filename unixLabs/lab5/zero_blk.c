#include <linux/module.h>
#include <linux/blkdev.h>
#include <linux/blk-mq.h>
#include <linux/highmem.h>

#define DEV_NAME  "zero_blk"
#define DEV_SIZE  (1024 * 1024 * 1024)   /* 1 GiB */

static int major;
static struct blk_mq_tag_set tag_set;
static struct gendisk *disk;

/*
 * Обработчик очереди blk-mq.
 * Лекция 7: блочное устройство — это интерфейс запросов, а не хранилище.
 * Лекция 6: устройство обслуживает только чтение, заполняя буфер нулями.
 * Синхронный режим: запрос завершается здесь же, в контексте вызова.
 */
static blk_status_t zero_queue_rq(struct blk_mq_hw_ctx *hctx,
                                  const struct blk_mq_queue_data *bd)
{
    struct request *rq = bd->rq;
    struct req_iterator iter;
    struct bio_vec bvec;

    blk_mq_start_request(rq);

    if (rq_data_dir(rq) == READ) {
        rq_for_each_segment(bvec, rq, iter) {
            void *buf = kmap_local_page(bvec.bv_page) + bvec.bv_offset;
            memset(buf, 0, bvec.bv_len);
            kunmap_local(buf);
        }
    }
    /* Запись игнорируется: устройство только для чтения */

    blk_mq_end_request(rq, BLK_STS_OK);
    return BLK_STS_OK;
}

static const struct blk_mq_ops zero_mq_ops = {
    .queue_rq = zero_queue_rq,
};

static const struct block_device_operations zero_fops = {
    .owner = THIS_MODULE,
};

static int __init zero_blk_init(void)
{
    int ret;

    major = register_blkdev(0, DEV_NAME);
    if (major < 0)
        return major;

    memset(&tag_set, 0, sizeof(tag_set));
    tag_set.ops = &zero_mq_ops;
    tag_set.nr_hw_queues = 1;
    tag_set.queue_depth = 128;
    tag_set.numa_node = NUMA_NO_NODE;
    tag_set.flags = BLK_MQ_F_SHOULD_MERGE;

    ret = blk_mq_alloc_tag_set(&tag_set);
    if (ret)
        goto err_unregister;

    disk = blk_mq_alloc_disk(&tag_set, NULL);
    if (IS_ERR(disk)) {
        ret = PTR_ERR(disk);
        goto err_free_tagset;
    }

    disk->major = major;
    disk->first_minor = 0;
    disk->fops = &zero_fops;
    strscpy(disk->disk_name, DEV_NAME, DISK_NAME_LEN);
    set_capacity(disk, DEV_SIZE / 512);

    ret = add_disk(disk);
    if (ret)
        goto err_cleanup_disk;

    pr_info("zero_blk: major=%d, capacity=%llu sectors\n",
            major, (u64)get_capacity(disk));
    return 0;

err_cleanup_disk:
    put_disk(disk);
err_free_tagset:
    blk_mq_free_tag_set(&tag_set);
err_unregister:
    unregister_blkdev(major, DEV_NAME);
    return ret;
}

static void __exit zero_blk_exit(void)
{
    /* Лекция 7: сначала остановить новые обращения, затем освободить ресурсы */
    del_gendisk(disk);
    put_disk(disk);
    blk_mq_free_tag_set(&tag_set);
    unregister_blkdev(major, DEV_NAME);
}

module_init(zero_blk_init);
module_exit(zero_blk_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Block device imitating /dev/zero");