/*
 * SPDX-FileCopyrightText: Copyright 2020-2026 OpenRTX Contributors
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "drivers/baseband/BK4819.h"
#include <assert.h>
#include <errno.h>
#include <pthread.h>

/*
 * REG_33 holds the outputs of all the GPIOs: changing one is a read, then a
 * write. Pins are changed from several threads (the rtx thread switches the
 * LNAs and PA, the TETRA speech thread the green LED): one at a time.
 */
static pthread_mutex_t reg33Mutex = PTHREAD_MUTEX_INITIALIZER;

static int gpio_bk4819_mode(const struct gpioDev *dev, const uint8_t pin,
                            const uint16_t mode)
{
    if (pin > 6)
        return -EINVAL;

    struct BK4819Priv *cfg = (struct BK4819Priv *)dev->priv;
    const struct BK4819 *bk4819 = cfg->bk4819;
    const uint16_t direction_mask = 0x4000U >> pin;
    const uint16_t output_mask = 0x0040U >> pin;
    uint16_t set_mask = 0;
    uint16_t clear_mask = 0;

    switch (mode) {
        case INPUT:
            cfg->gpio_active_low_mask &= ~(1U << pin);
            set_mask = direction_mask;
            break;

        case OUTPUT:
            cfg->gpio_active_low_mask &= ~(1U << pin);
            clear_mask = direction_mask | output_mask;
            break;

        case OUTPUT_ACTIVE_LOW:
            cfg->gpio_active_low_mask |= 1U << pin;
            set_mask = output_mask;
            clear_mask = direction_mask;
            break;

        default:
            return -ENOTSUP;
    }

    pthread_mutex_lock(&reg33Mutex);
    uint16_t value = BK4819_readReg(bk4819, BK4819_REG_33);
    value |= set_mask;
    value &= ~clear_mask;

    BK4819_writeReg(bk4819, BK4819_REG_33, value);
    pthread_mutex_unlock(&reg33Mutex);
    return 0;
}

static void gpio_bk4819_set(const struct gpioDev *dev, const uint8_t pin)
{
    assert(pin <= 6);
    const struct BK4819Priv *cfg = dev->priv;
    const struct BK4819 *bk4819 = cfg->bk4819;
    pthread_mutex_lock(&reg33Mutex);
    uint16_t value = BK4819_readReg(bk4819, BK4819_REG_33);

    if (cfg->gpio_active_low_mask & (1U << pin))
        value &= ~(0x0040U >> pin);
    else
        value |= 0x0040U >> pin;
    BK4819_writeReg(bk4819, BK4819_REG_33, value);
    pthread_mutex_unlock(&reg33Mutex);
}

static void gpio_bk4819_clear(const struct gpioDev *dev, const uint8_t pin)
{
    assert(pin <= 6);
    const struct BK4819Priv *cfg = dev->priv;
    const struct BK4819 *bk4819 = cfg->bk4819;
    pthread_mutex_lock(&reg33Mutex);
    uint16_t value = BK4819_readReg(bk4819, BK4819_REG_33);

    if (cfg->gpio_active_low_mask & (1U << pin))
        value |= 0x0040U >> pin;
    else
        value &= ~(0x0040U >> pin);
    BK4819_writeReg(bk4819, BK4819_REG_33, value);
    pthread_mutex_unlock(&reg33Mutex);
}

static bool gpio_bk4819_read(const struct gpioDev *dev, const uint8_t pin)
{
    assert(pin <= 6);
    const struct BK4819Priv *cfg = dev->priv;
    const struct BK4819 *bk4819 = cfg->bk4819;

    const bool high = (BK4819_readReg(bk4819, BK4819_REG_0A) & (0x0040U >> pin))
                   != 0;
    return high != ((cfg->gpio_active_low_mask & (1U << pin)) != 0);
}

const struct gpioApi gpioBK4819_ops = { .mode = &gpio_bk4819_mode,
                                        .set = &gpio_bk4819_set,
                                        .clear = &gpio_bk4819_clear,
                                        .read = &gpio_bk4819_read };
