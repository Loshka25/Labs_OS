#include <linux/errno.h>
#include <linux/module.h>
#include <linux/printk.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <linux/time.h>
#include <linux/timekeeping.h>

static struct proc_dir_entry *proc_file;

static int tsulab_show(struct seq_file *seq, void *unused)
{
    time64_t now = ktime_get_real_seconds();
    time64_t target;
    struct tm tm;

    time64_to_tm(now, 0, &tm);
    target = mktime64(tm.tm_year + 1900, 12, 31, 23, 59, 59);

    seq_printf(seq, "%lld\n", (long long)(target - now));
    return 0;
}

static int tsulab_open(struct inode *inode, struct file *file)
{
    return single_open(file, tsulab_show, NULL);
}

static const struct proc_ops proc_file_ops = {
    .proc_open = tsulab_open,
    .proc_read = seq_read,
    .proc_lseek = seq_lseek,
    .proc_release = single_release,
};

static int __init tsulab_init(void)
{
    proc_file = proc_create("tsulab", 0644, NULL, &proc_file_ops);
    if (!proc_file)
        return -ENOMEM;

    pr_info("Welcome to the Tomsk State University\n");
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
