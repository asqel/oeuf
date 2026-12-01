#include "oeuf.h"

int main() {
	oe_bigint_t a = {0};
	oe_bigint_t b = {0};
	if (oe_bigint_init(&a) || oe_bigint_init(&b)) {
		oe_bigint_free(&a);
		oe_bigint_free(&b);
		perror("malloc");
		return 1;
	}

	a.sign = 1;
	oe_bigint_add2(&b, 10);

	printf("before\na: ");
	oe_bigint_print_hex(&a);
	printf("\n");
	printf("b: ");
	oe_bigint_print_hex(&b);
	printf("\n");
	if (oe_bigint_sub(&a, &b)) {
		printf("ERROR\n");
		oe_bigint_free(&a);
		oe_bigint_free(&b);
		return 1;
	}

	printf("after\na: ");
	oe_bigint_print_hex(&a);
	printf("\n");
	printf("b: ");
	oe_bigint_print_hex(&b);
	printf("\n");

	oe_bigint_free(&a);
	oe_bigint_free(&b);
}
