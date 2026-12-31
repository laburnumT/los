#include <stddef.h>
#include <stdint.h>

#include <kernel/sched.h>
#include <kernel/timer.h>

#include <drivers/pic.h>
#include <drivers/pit.h>

#include "context.h"
#include "idt.h"
#include "interrupt.h"

static volatile size_t LOS_TIMER = 0;

static void interrupt_irq_0(struct interrupt_stack_frame *frame)
{
        (void)frame;
        ++LOS_TIMER;
        pic_send_eoi(0);
        if (!(LOS_TIMER % SCHED_TIME_SLICE))
                SCHED_DO_RESCHED = 1;
}

void timer_sleep(size_t millis)
{
        size_t ticks = (millis * LOS_TIMER_FREQUENCY + 999) / 1000;
        size_t end   = LOS_TIMER + ticks;
        for (; LOS_TIMER < end;)
                __asm__("hlt");
}

void timer_init(uint32_t frequency)
{
        pit_init(frequency);
        interrupt_set_handler(PIC_OFFSET + 0, interrupt_irq_0);
}
