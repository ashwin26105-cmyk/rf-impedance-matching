/*
 * TM4C123G hardware layer.
 *
 *  PE3 AIN0   forward AD8307 output
 *  PE2 AIN1   reflected AD8307 output
 *  PA2 SSI0CLK  -> 74HC595 SRCLK
 *  PA5 SSI0TX   -> 74HC595 SER
 *  PA3 SSI0FSS  -> 74HC595 RCLK (rises at the end of the frame = latch)
 *  PF4 SW1    manual tune
 *  PF3 green  matched
 *  PF1 red    mismatched / tuning
 *  PA0/PA1    UART0
 */
#include <stdint.h>
#include <stdbool.h>
#include "inc/hw_memmap.h"
#include "driverlib/sysctl.h"
#include "driverlib/gpio.h"
#include "driverlib/pin_map.h"
#include "driverlib/adc.h"
#include "driverlib/ssi.h"
#include "driverlib/uart.h"
#include "driverlib/systick.h"
#include "driverlib/interrupt.h"
#include "rf_config.h"
#include "hal.h"

static volatile uint32_t g_ms;

void SysTick_Handler(void)
{
    g_ms++;
}

uint32_t hal_millis(void)
{
    return g_ms;
}

void hal_delay_ms(uint32_t ms)
{
    uint32_t start = g_ms;
    while ((g_ms - start) < ms) { }
}

static void periph_on(uint32_t p)
{
    SysCtlPeripheralEnable(p);
    while (!SysCtlPeripheralReady(p)) { }
}

void hal_init(void)
{
    SysCtlClockSet(SYSCTL_SYSDIV_5 | SYSCTL_USE_PLL | SYSCTL_XTAL_16MHZ | SYSCTL_OSC_MAIN);

    periph_on(SYSCTL_PERIPH_GPIOA);
    periph_on(SYSCTL_PERIPH_GPIOE);
    periph_on(SYSCTL_PERIPH_GPIOF);
    periph_on(SYSCTL_PERIPH_ADC0);
    periph_on(SYSCTL_PERIPH_SSI0);
    periph_on(SYSCTL_PERIPH_UART0);

    /* Detectors: sequencer 1, two steps */
    GPIOPinTypeADC(GPIO_PORTE_BASE, GPIO_PIN_2 | GPIO_PIN_3);
    ADCHardwareOversampleConfigure(ADC0_BASE, 16);
    ADCSequenceConfigure(ADC0_BASE, 1, ADC_TRIGGER_PROCESSOR, 0);
    ADCSequenceStepConfigure(ADC0_BASE, 1, 0, ADC_CTL_CH0);
    ADCSequenceStepConfigure(ADC0_BASE, 1, 1, ADC_CTL_CH1 | ADC_CTL_IE | ADC_CTL_END);
    ADCSequenceEnable(ADC0_BASE, 1);
    ADCIntClear(ADC0_BASE, 1);

    /* Relay shift registers: SPI mode 0, 1 MHz, 16-bit frames */
    GPIOPinConfigure(GPIO_PA2_SSI0CLK);
    GPIOPinConfigure(GPIO_PA3_SSI0FSS);
    GPIOPinConfigure(GPIO_PA5_SSI0TX);
    GPIOPinTypeSSI(GPIO_PORTA_BASE, GPIO_PIN_2 | GPIO_PIN_3 | GPIO_PIN_5);
    SSIConfigSetExpClk(SSI0_BASE, SysCtlClockGet(), SSI_FRF_MOTO_MODE_0,
                       SSI_MODE_MASTER, 1000000, 16);
    SSIEnable(SSI0_BASE);

    /* Button + LEDs */
    GPIOPinTypeGPIOInput(GPIO_PORTF_BASE, GPIO_PIN_4);
    GPIOPadConfigSet(GPIO_PORTF_BASE, GPIO_PIN_4, GPIO_STRENGTH_2MA, GPIO_PIN_TYPE_STD_WPU);
    GPIOPinTypeGPIOOutput(GPIO_PORTF_BASE, GPIO_PIN_1 | GPIO_PIN_3);

    /* UART0 115200 8N1 */
    GPIOPinConfigure(GPIO_PA0_U0RX);
    GPIOPinConfigure(GPIO_PA1_U0TX);
    GPIOPinTypeUART(GPIO_PORTA_BASE, GPIO_PIN_0 | GPIO_PIN_1);
    UARTConfigSetExpClk(UART0_BASE, SysCtlClockGet(), UART_BAUD,
                        UART_CONFIG_WLEN_8 | UART_CONFIG_STOP_ONE | UART_CONFIG_PAR_NONE);

    SysTickPeriodSet(SysCtlClockGet() / 1000u);
    SysTickIntEnable();
    SysTickEnable();
    IntMasterEnable();

    hal_set_relays(0);      /* bypass: L = 0, C = 0 */
}

void hal_read_detectors(float *fwd_mV, float *ref_mV)
{
    uint32_t raw[4];
    uint32_t sf = 0, sr = 0;

    for (uint32_t k = 0; k < MEAS_AVG; k++) {
        ADCProcessorTrigger(ADC0_BASE, 1);
        while (!ADCIntStatus(ADC0_BASE, 1, false)) { }
        ADCIntClear(ADC0_BASE, 1);
        ADCSequenceDataGet(ADC0_BASE, 1, raw);
        sf += raw[0];
        sr += raw[1];
    }
    *fwd_mV = (float)sf / MEAS_AVG * 3300.0f / 4095.0f;
    *ref_mV = (float)sr / MEAS_AVG * 3300.0f / 4095.0f;
}

void hal_set_relays(uint16_t word)
{
    SSIDataPut(SSI0_BASE, word);
    while (SSIBusy(SSI0_BASE)) { }
}

bool hal_tune_button(void)
{
    return GPIOPinRead(GPIO_PORTF_BASE, GPIO_PIN_4) == 0;
}

void hal_leds(bool green, bool red)
{
    GPIOPinWrite(GPIO_PORTF_BASE, GPIO_PIN_1 | GPIO_PIN_3,
                 (green ? GPIO_PIN_3 : 0) | (red ? GPIO_PIN_1 : 0));
}

void hal_uart_write(const char *s)
{
    while (*s) {
        UARTCharPut(UART0_BASE, *s++);
    }
}
