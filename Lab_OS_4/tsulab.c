#include <linux/delay.h>
#include <linux/errno.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/printk.h>
#include <linux/random.h>
#include <linux/workqueue.h>

#define NUM_WORKS 5
#define MIN_STAGES 2
#define MAX_STAGES 5
#define MAX_ACTIVE 2

struct lab_work {
    struct work_struct work;
    unsigned int id;
    unsigned int stages;
    unsigned int completed;
};

static struct lab_work items[NUM_WORKS];
static struct workqueue_struct *queue;

static void lab_work_handler(struct work_struct *work)
{
    struct lab_work *item;
    unsigned int stage;

    item = container_of(work, struct lab_work, work);
    
    pr_info("work %u started with %u stages\n", item->id, item->stages);
    
    for (stage = 0; stage < item->stages; ++stage) {
        pr_info("work %u: stage %u/%u\n",
                item->id, stage + 1, item->stages);
        msleep(1000);
        item->completed = stage + 1;
    }

    pr_info("work %u finished: %u/%u stages\n",
            item->id, item->completed, item->stages);
}

static int __init tsulab_init(void)
{
    unsigned int i;

    queue = alloc_workqueue("tsulab_queue", WQ_UNBOUND, MAX_ACTIVE);
    if (!queue)
        return -ENOMEM;

    pr_info("tsulab: creating queue with max_active=%d\n", MAX_ACTIVE);

    for (i = 0; i < NUM_WORKS; ++i) {
        items[i].id = i + 1;
        items[i].stages = get_random_u32_inclusive(MIN_STAGES, MAX_STAGES);
        items[i].completed = 0;
        INIT_WORK(&items[i].work, lab_work_handler);
        queue_work(queue, &items[i].work);
        pr_info("tsulab: queued work %u with %u stages\n", items[i].id, items[i].stages);
    }

    return 0;
}

static void __exit tsulab_exit(void)
{
    pr_info("tsulab: flushing workqueue and waiting for completion\n");
    flush_workqueue(queue);
    destroy_workqueue(queue);
    pr_info("tsulab: all works completed, queue destroyed\n");
}

module_init(tsulab_init);
module_exit(tsulab_exit);
MODULE_LICENSE("GPL");
