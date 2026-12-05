/**
 * @file uart.c
 * @brief Soros kommunikáció a kártya virtuális COM portján (UART0, 115200 baud, 8N1).
 *
 * A projektben nincs emlib USART modul (em_usart.c), ezért az UART-ot
 * közvetlenül a regisztereken keresztül állítjuk be. Így nem kell a
 * projekthez új Simplicity Studio komponenst adni.
 *
 * Körpufferek: egy-egy írója és olvasója van (megszakítás ↔ főciklus).
 * A fej- és farokindexet mindig csak az egyik oldal írja, és egy 32 bites
 * írás a Cortex-M3-on nem szakadhat félbe, ezért nincs szükség zárolásra.
 */

#include "uart.h"

#include <string.h>

#include "em_device.h"
#include "em_cmu.h"
#include "em_gpio.h"

/** Az STK3700-on a virtuális COM port az UART0 1. lábkiosztásán van: TX = PE0, RX = PE1. */
#define UART_TX_PORT gpioPortE
#define UART_TX_PIN  0
#define UART_RX_PORT gpioPortE
#define UART_RX_PIN  1

#define UART_BAUDRATE 115200U

/** A pufferek mérete (2 hatványa, hogy a körbefordulás egy maszkolás legyen). */
#define RX_BUFFER_SIZE 256U
#define TX_BUFFER_SIZE 1024U

/** Egy körpuffer: a megszakítás és a főciklus között adja át a bájtokat. */
typedef struct {
  volatile uint8_t *data;
  uint32_t size;
  volatile uint32_t head; /**< ide ír a termelő */
  volatile uint32_t tail; /**< innen olvas a fogyasztó */
} ring_buffer_t;

static uint8_t rx_storage[RX_BUFFER_SIZE];
static uint8_t tx_storage[TX_BUFFER_SIZE];
static ring_buffer_t rx_ring = { rx_storage, RX_BUFFER_SIZE, 0, 0 };
static ring_buffer_t tx_ring = { tx_storage, TX_BUFFER_SIZE, 0, 0 };

/** A félig összeállt beérkező sor (csak a főciklus használja). */
static char line_buffer[UART_LINE_MAX];
static size_t line_length = 0;
static bool line_discarding = false;

/* ---------- Körpuffer ---------- */

/**
 * @brief A pufferben lévő bájtok száma.
 * @param rb A puffer.
 * @return A bájtok száma.
 */
static uint32_t ring_count(const ring_buffer_t *rb)
{
  return (rb->head - rb->tail) & (rb->size - 1U);
}

/**
 * @brief A pufferben lévő szabad hely (egy hely mindig üresen marad, hogy
 *        a „tele” és az „üres” állapot megkülönböztethető legyen).
 * @param rb A puffer.
 * @return A szabad bájtok száma.
 */
static uint32_t ring_free(const ring_buffer_t *rb)
{
  return rb->size - 1U - ring_count(rb);
}

/**
 * @brief Betesz egy bájtot (csak akkor hívható, ha van szabad hely).
 * @param rb   A puffer.
 * @param byte A bájt.
 */
static void ring_put(ring_buffer_t *rb, uint8_t byte)
{
  rb->data[rb->head] = byte;
  rb->head = (rb->head + 1U) & (rb->size - 1U);
}

/**
 * @brief Kivesz egy bájtot (csak akkor hívható, ha a puffer nem üres).
 * @param rb A puffer.
 * @return A bájt.
 */
static uint8_t ring_get(ring_buffer_t *rb)
{
  uint8_t byte = rb->data[rb->tail];
  rb->tail = (rb->tail + 1U) & (rb->size - 1U);
  return byte;
}

/* ---------- Megszakítások ---------- */

/**
 * @brief UART0 vételi megszakítás: a beérkezett bájtot a vételi pufferbe teszi.
 *
 * Ha a puffer tele van, a bájt elveszik – ekkor a protokoll-feldolgozó egy
 * hibás sort lát, és eldobja.
 */
void UART0_RX_IRQHandler(void)
{
  while (UART0->STATUS & USART_STATUS_RXDATAV) {
    uint8_t byte = (uint8_t)UART0->RXDATA;
    if (ring_free(&rx_ring) > 0U) {
      ring_put(&rx_ring, byte);
    }
  }
}

/**
 * @brief UART0 adási megszakítás: amíg van mit küldeni, tölti az adóregisztert.
 *
 * Akkor fut, amikor az adó kész egy újabb bájtra (TXBL). Ha kiürült a
 * puffer, kikapcsoljuk, különben folyamatosan újra meghívódna.
 */
void UART0_TX_IRQHandler(void)
{
  while ((UART0->STATUS & USART_STATUS_TXBL) && ring_count(&tx_ring) > 0U) {
    UART0->TXDATA = ring_get(&tx_ring);
  }
  if (ring_count(&tx_ring) == 0U) {
    UART0->IEN &= ~USART_IEN_TXBL;
  }
}

/* ---------- Nyilvános függvények ---------- */

void uart_init(void)
{
  CMU_ClockEnable(cmuClock_HFPER, true);
  CMU_ClockEnable(cmuClock_GPIO, true);
  CMU_ClockEnable(cmuClock_UART0, true);

  /* TX: kimenet, alapból magas (a soros vonal nyugalmi szintje);
     RX: bemenet. */
  GPIO_PinModeSet(UART_TX_PORT, UART_TX_PIN, gpioModePushPull, 1);
  GPIO_PinModeSet(UART_RX_PORT, UART_RX_PIN, gpioModeInput, 0);

  /* Osztó aszinkron módban, 16-szoros mintavétellel:
       CLKDIV = 256 * (f_HFPER / (16 * baud) - 1) = 16 * f_HFPER / baud - 256
     (a második alak nem csordul túl 32 biten). Az alsó 6 bitet a hardver
     nem használja, ezért maszkoljuk. */
  uint32_t f_hfper = CMU_ClockFreqGet(cmuClock_HFPER);
  uint32_t clkdiv = (16U * f_hfper + UART_BAUDRATE / 2U) / UART_BAUDRATE - 256U;
  UART0->CLKDIV = clkdiv & _USART_CLKDIV_DIV_MASK;

  UART0->CTRL = USART_CTRL_OVS_X16;
  UART0->FRAME = USART_FRAME_DATABITS_EIGHT | USART_FRAME_PARITY_NONE |
                 USART_FRAME_STOPBITS_ONE;
  UART0->ROUTE = USART_ROUTE_RXPEN | USART_ROUTE_TXPEN | USART_ROUTE_LOCATION_LOC1;

  UART0->CMD = USART_CMD_CLEARRX | USART_CMD_CLEARTX;
  UART0->IFC = _USART_IFC_MASK;
  UART0->IEN = USART_IEN_RXDATAV;   /* a TXBL-t csak küldéskor kapcsoljuk be */

  NVIC_ClearPendingIRQ(UART0_RX_IRQn);
  NVIC_ClearPendingIRQ(UART0_TX_IRQn);
  NVIC_EnableIRQ(UART0_RX_IRQn);
  NVIC_EnableIRQ(UART0_TX_IRQn);

  UART0->CMD = USART_CMD_RXEN | USART_CMD_TXEN;
}

bool uart_read_line(char *line, size_t size)
{
  while (ring_count(&rx_ring) > 0U) {
    char c = (char)ring_get(&rx_ring);

    if (c == '\n') {
      bool complete = !line_discarding;
      size_t length = line_length;
      line_length = 0;
      line_discarding = false;

      /* Ha a túloldal \r\n-nel küld (pl. picocom), a \r-t levágjuk. */
      if (length > 0 && line_buffer[length - 1] == '\r') {
        length--;
      }
      if (complete && length < size) {
        memcpy(line, line_buffer, length);
        line[length] = '\0';
        return true;
      }
      continue; /* túl hosszú sor volt: eldobjuk, jöhet a következő */
    }

    if (line_length < sizeof line_buffer - 1U) {
      line_buffer[line_length++] = c;
    } else {
      /* A sor nem fér el: a következő \n-ig mindent eldobunk. */
      line_discarding = true;
    }
  }
  return false;
}

bool uart_send_line(const char *line)
{
  size_t length = strlen(line);

  /* Csak egész sort teszünk a pufferbe, hogy a Linux oldal sose kapjon
     félbevágott üzenetet. A szabad helyet a főciklus számolja, miközben
     a megszakítás közben fogyaszthat – így legfeljebb több hely lesz. */
  if (length + 1U > ring_free(&tx_ring)) {
    return false;
  }
  for (size_t i = 0; i < length; i++) {
    ring_put(&tx_ring, (uint8_t)line[i]);
  }
  ring_put(&tx_ring, (uint8_t)'\n');

  /* Bekapcsoljuk az „adó kész” megszakítást: az elkezdi kiküldeni a puffert. */
  UART0->IEN |= USART_IEN_TXBL;
  return true;
}
