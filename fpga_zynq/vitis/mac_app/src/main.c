#include <stdio.h>
#include <string.h>
#include "xil_io.h"
#include "xpseudo_asm.h"
#include "xiltimer.h"

static int aiprint(const char *s) { printf("%s\r\n", s); return 0; }
static int aiprint_uint(const char *fmt, unsigned int v) { printf(fmt, v); printf("\r\n"); return 0; }

#include "aifes_f32_fnn.h"

#define MAC_BASE  0x43C00000
#define MAC_X     (MAC_BASE + 0x0)
#define MAC_W     (MAC_BASE + 0x4)
#define MAC_ACC   (MAC_BASE + 0x8)
#define MAC_CTRL  (MAC_BASE + 0xC)

static float input_data[INPUTS];
static float out_cpu[OUTPUTS];
static float out_ip[OUTPUTS];

static unsigned long nb_attentes = 0;

static u32 f2u(float f) { u32 u; memcpy(&u, &f, 4); return u; }
static float u2f(u32 u) { float f; memcpy(&f, &u, 4); return f; }

static void mac_clear(void)
{
    Xil_Out32(MAC_CTRL, 1);
    dsb();
}

static void mac_add(float x, float w)
{
    Xil_Out32(MAC_X, f2u(x));
    Xil_Out32(MAC_W, f2u(w));
    dsb();
    while ((Xil_In32(MAC_CTRL) & 1) == 0) {
        nb_attentes++;
    }
}

static float mac_result(void)
{
    return u2f(Xil_In32(MAC_ACC));
}

// remplace aimath_f32_default_linear : y = x.W + b, la somme sur k est faite par l'IP
static void linear_mac(const aitensor_t *a, const aitensor_t *b, const aitensor_t *c, aitensor_t *result)
{
    float *x    = (float *) a->data;
    float *w    = (float *) b->data;
    float *bias = (float *) c->data;
    float *y    = (float *) result->data;
    int n_in  = a->shape[1];
    int n_out = b->shape[1];

    for (int j = 0; j < n_out; j++) {
        mac_clear();
        for (int k = 0; k < n_in; k++) {
            mac_add(x[k], w[k * n_out + j]);
        }
        y[j] = mac_result() + bias[j];
    }
}

int main(void)
{
    XTime t0, t1;
    int nb_diff = 0;

    printf("\r\n=== AIfES : CPU vs IP MAC ===\r\n");

    if (aifes_f32_fnn_create_model() != 0) {
        printf("Erreur : creation du modele\r\n");
        return 1;
    }

    for (int i = 0; i < INPUTS; i++) {
        input_data[i] = 0.0f;
    }

    aifes_f32_fnn_inference(input_data, out_cpu);
    XTime_GetTime(&t0);
    aifes_f32_fnn_inference(input_data, out_cpu);
    XTime_GetTime(&t1);
    double ms_cpu = 1000.0 * (double)(t1 - t0) / (COUNTS_PER_SECOND);

    dense_layer_1.linear = linear_mac;
    dense_layer_2.linear = linear_mac;
    dense_layer_3.linear = linear_mac;
    dense_layer_4.linear = linear_mac;
    dense_layer_5.linear = linear_mac;

    XTime_GetTime(&t0);
    aifes_f32_fnn_inference(input_data, out_ip);
    XTime_GetTime(&t1);
    double ms_ip = 1000.0 * (double)(t1 - t0) / (COUNTS_PER_SECOND);

    for (int i = 0; i < OUTPUTS; i++) {
        printf("classe %d : CPU %f (%08x)  IP %f (%08x)\r\n", i,
               out_cpu[i], (unsigned int)f2u(out_cpu[i]),
               out_ip[i], (unsigned int)f2u(out_ip[i]));
        if (f2u(out_cpu[i]) != f2u(out_ip[i])) {
            nb_diff++;
        }
    }
    printf("differences : %d\r\n", nb_diff);
    printf("temps CPU    : %.3f ms\r\n", ms_cpu);
    printf("temps IP MAC : %.3f ms\r\n", ms_ip);

    printf("lectures du statut par MAC : %.2f\r\n", 1.0 + (double)nb_attentes / 574080.0);

    XTime_GetTime(&t0);
    for (int i = 0; i < 1000; i++) {
        Xil_Out32(MAC_X, 0);
        dsb();
    }
    XTime_GetTime(&t1);
    printf("1 ecriture AXI : %.1f ns\r\n", 1e9 * (double)(t1 - t0) / (COUNTS_PER_SECOND) / 1000);

    volatile u32 v;
    XTime_GetTime(&t0);
    for (int i = 0; i < 1000; i++) {
        v = Xil_In32(MAC_CTRL);
    }
    XTime_GetTime(&t1);
    printf("1 lecture AXI  : %.1f ns\r\n", 1e9 * (double)(t1 - t0) / (COUNTS_PER_SECOND) / 1000);
    (void)v;

    return 0;
}