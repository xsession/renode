/*
 * MC68331 module registers (SIMCR MM = 1: $FFF000; reached here with 32-bit addresses $FFFFFxxx).
 *
 * Copyright (c) 2026 embeddyn contributors
 * This file is licensed under the MIT License.
 */
#pragma once
#include <stdint.h>

#define R16(a) (*(volatile uint16_t *)(a))
#define R8(a)  (*(volatile uint8_t *)(a))

/* SIM */
#define SIMCR   R16(0xFFFFFA00)
#define SYNCR   R16(0xFFFFFA04)
#define RSR     R8(0xFFFFFA07)
#define PORTE   R8(0xFFFFFA11)
#define DDRE    R8(0xFFFFFA15)
#define PORTF   R8(0xFFFFFA19)
#define SYPCR   R8(0xFFFFFA21)
#define PICR    R16(0xFFFFFA22)
#define PITR    R16(0xFFFFFA24)
#define SWSR    R8(0xFFFFFA27)

/* GPT */
#define GPTMCR  R16(0xFFFFF900)
#define GPT_ICR R16(0xFFFFF904)
#define DDRGP   R8(0xFFFFF906)
#define PORTGP  R8(0xFFFFF907)
#define TCNT    R16(0xFFFFF90A)
#define TOC1    R16(0xFFFFF914)
#define TOC2    R16(0xFFFFF916)
#define TCTL1   R8(0xFFFFF91E)
#define TMSK1   R8(0xFFFFF920)
#define TMSK2   R8(0xFFFFF921)
#define TFLG1   R8(0xFFFFF922)
#define TFLG2   R8(0xFFFFF923)

/* QSM */
#define QSMCR   R16(0xFFFFFC00)
#define QILR    R8(0xFFFFFC04)
#define QIVR    R8(0xFFFFFC05)
#define SCCR0   R16(0xFFFFFC08)
#define SCCR1   R16(0xFFFFFC0A)
#define SCSR    R16(0xFFFFFC0C)
#define SCDR    R16(0xFFFFFC0E)
#define SPCR0   R16(0xFFFFFC18)
#define SPCR1   R16(0xFFFFFC1A)
#define SPCR2   R16(0xFFFFFC1C)
#define SPSR    R8(0xFFFFFC1F)
#define QSPI_RR(n) R16(0xFFFFFD00 + 2 * (n))
#define QSPI_TR(n) R16(0xFFFFFD20 + 2 * (n))
#define QSPI_CR(n) R8(0xFFFFFD40 + (n))
