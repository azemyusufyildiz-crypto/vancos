#ifndef VANCOS_ARM64_SPINLOCK_H
#define VANCOS_ARM64_SPINLOCK_H

/* Minimal SMP spinlock. The lock is held with local interrupts masked so the
 * same CPU cannot re-enter the critical section from an IRQ. Critical sections
 * must stay short and must never call smp_tlb_shootdown_all() (which waits for
 * the other CPUs to answer an SGI while they may be spinning here). */

typedef struct {
    volatile unsigned int v;
} spinlock_t;

#define SPINLOCK_INIT { 0u }

static inline unsigned long daif_save(void)
{
    unsigned long f;
    __asm__ volatile("mrs %0, daif" : "=r"(f) :: "memory");
    return f;
}

static inline void daif_restore(unsigned long f)
{
    __asm__ volatile("msr daif, %0" :: "r"(f) : "memory");
}

static inline void local_irq_disable(void)
{
    __asm__ volatile("msr daifset, #2" ::: "memory");
}

static inline void local_irq_enable(void)
{
    __asm__ volatile("msr daifclr, #2" ::: "memory");
}

static inline void cpu_relax(void)
{
    __asm__ volatile("yield" ::: "memory");
}

static inline void spin_lock(spinlock_t *l)
{
    while(__sync_lock_test_and_set(&l->v, 1u))
        cpu_relax();
}

static inline void spin_unlock(spinlock_t *l)
{
    __sync_lock_release(&l->v);
}

static inline void spin_lock_irqsave(spinlock_t *l, unsigned long *flags)
{
    *flags = daif_save();
    local_irq_disable();
    while(__sync_lock_test_and_set(&l->v, 1u))
        cpu_relax();
}

static inline void spin_unlock_irqrestore(spinlock_t *l, unsigned long flags)
{
    __sync_lock_release(&l->v);
    daif_restore(flags);
}

#endif
