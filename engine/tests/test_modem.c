/* Run from engine/ after tests/gen_modem_vectors.py and tests/gen_modem_e2e.py (see tests/run.sh). */
#include "modem_test.h"
#include "modem_rlnc.h"

int modem_failures;

int main(void) {
    test_modem_fec();
    test_modem_pkt();
    test_modem_rlnc();
    test_modem_e2e();
    printf("modem: sizeof(tc_rlnc) = %zu, GF tables = 768, rows buffer K=160 D=200: %u bytes\n",
           sizeof(tc_rlnc), (unsigned)tc_rlnc_bytes(160, 200));
    if (modem_failures) { printf("modem: %d FAILED\n", modem_failures); return 1; }
    printf("modem: all tests passed\n");
    return 0;
}
