#include <stdio.h>
#include <string.h>
#include "xil_io.h"
#include "xpseudo_asm.h"
#include "xiltimer.h"

#define MAC_BASE  0x43C00000
#define MAC_X     (MAC_BASE + 0x0)
#define MAC_W     (MAC_BASE + 0x4)
#define MAC_ACC   (MAC_BASE + 0x8)
#define MAC_CTRL  (MAC_BASE + 0xC)

#define N_TEST 784

static float x_test[N_TEST];
static float w_test[N_TEST];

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
    }
}

static float mac_result(void)
{
    return u2f(Xil_In32(MAC_ACC));
}

int main(void)
{
    XTime t0, t1;
    float acc_cpu, acc_ip;

    printf("\r\n=== Test IP MAC ===\r\n");

    // neurone 1 du testbench : attendu 0.5 (3f000000)
    mac_clear();
    mac_add(1.0f, 2.0f);
    mac_add(3.0f, 0.5f);
    mac_add(-1.5f, 2.0f);
    acc_ip = mac_result();
    printf("neurone 1 : %f (%08x)\r\n", acc_ip, (unsigned int)f2u(acc_ip));

    // neurone 2 du testbench : attendu 0.4 (3ecccccc)
    mac_clear();
    mac_add(0.1f, 0.2f);
    mac_add(0.3f, 0.4f);
    mac_add(0.5f, -0.6f);
    mac_add(0.7f, 0.8f);
    acc_ip = mac_result();
    printf("neurone 2 : %f (%08x)\r\n", acc_ip, (unsigned int)f2u(acc_ip));

    // neurone de 784 entrees, comme la couche 1 : comparaison CPU / IP
    for (int i = 0; i < N_TEST; i++) {
        x_test[i] = (float)(i % 17) / 17.0f;
        w_test[i] = ((float)(i % 13) - 6.0f) / 13.0f;
    }

    acc_cpu = 0.0f;
    for (int i = 0; i < N_TEST; i++) {
        acc_cpu += x_test[i] * w_test[i];
    }

    XTime_GetTime(&t0);
    acc_cpu = 0.0f;
    for (int i = 0; i < N_TEST; i++) {
        acc_cpu += x_test[i] * w_test[i];
    }
    XTime_GetTime(&t1);
    double ns_cpu = 1e9 * (double)(t1 - t0) / (COUNTS_PER_SECOND) / N_TEST;

    XTime_GetTime(&t0);
    mac_clear();
    for (int i = 0; i < N_TEST; i++) {
        mac_add(x_test[i], w_test[i]);
    }
    acc_ip = mac_result();
    XTime_GetTime(&t1);
    double ns_ip = 1e9 * (double)(t1 - t0) / (COUNTS_PER_SECOND) / N_TEST;

    printf("784 MAC CPU : %f (%08x)\r\n", acc_cpu, (unsigned int)f2u(acc_cpu));
    printf("784 MAC IP  : %f (%08x)\r\n", acc_ip, (unsigned int)f2u(acc_ip));
    printf("temps par MAC : CPU %.1f ns, IP %.1f ns\r\n", ns_cpu, ns_ip);

    return 0;
}