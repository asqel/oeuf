#include "oeuf.h"

#define NORMALIZE_LEN(X) ((X) + (OE_BIGINT_ALLOC_INC - ((X) % OE_BIGINT_ALLOC_INC)))

// -i funcs does not check signs

static int oe_bigint_add_i(oe_bigint_t *self, oe_bigint_t *other) {
	size_t new_len = self->len;
	if (new_len < other->len)
		new_len = other->len;
	new_len++;
	if (new_len % OE_BIGINT_ALLOC_INC)
		new_len = NORMALIZE_LEN(new_len);
	
	if (new_len > self->alloc_len) {
		int64_t *tmp = realloc(self->parts, sizeof(int64_t) * new_len);
		if (!tmp)
			return 1;
		self->alloc_len = new_len;
		self->parts = tmp;
	}
	for (size_t i = self->len; i < self->alloc_len; i++)
		self->parts[i] = 0;
	self->len = new_len;
	for (size_t i = 0; i < other->len; i++)
		self->parts[i] += other->parts[i];
	for (size_t i = 0; i < self->len - 1; i++) {
		self->parts[i + 1] += self->parts[i] >> 32;
		self->parts[i] &= 0xFFFFFFFF;
	}
	while (self->len && !self->parts[self->len - 1])
		self->len--;	
	return 0;
}

static int oe_bigint_sub_i(oe_bigint_t *self, oe_bigint_t *other);

static int oe_bigint_sub_i_greater(oe_bigint_t *self, oe_bigint_t *other) {
	oe_bigint_t res = {0};
	oe_bigint_copy(&res, other);

	if (oe_bigint_sub_i(&res, self)) {
		oe_bigint_free(&res);
		return 1;
	}
	res.sign = !self->sign;

	oe_bigint_free(self);
	*self = res;
	return 0;
}


static int oe_bigint_sub_i(oe_bigint_t *self, oe_bigint_t *other) {
	if (other->len > self->len)
		return oe_bigint_sub_i_greater(self, other);
	if (other->len == self->len && self->parts[self->len - 1] < other->parts[other->len - 1])
		return oe_bigint_sub_i_greater(self, other);

	size_t i = 0;
	for (i = 0; i < other->len; i++)
		self->parts[i] -= other->parts[i];

	i = 0;
	while (i < self->len - 1 && self->parts[i] < 0) {
		self->parts[i + 1]--;
		self->parts[i] = UINT32_MAX - (-self->parts[i]) + 1;
		i++;
	}

	while (self->len && !self->parts[self->len - 1])
		self->len--;	

	
	return 0;
}

int oe_bigint_add(oe_bigint_t *self, oe_bigint_t *other) {
	uint8_t signs = (self->sign << 1) | other->sign;
	switch (signs) {
		case 0b00: // + / +
			return oe_bigint_add_i(self, other);
		case 0b11: // - / -
			return oe_bigint_add_i(self, other);
		case 0b01: // + / - : sub
		case 0b10: // - / +: sub also -(|a| - |b|)
			return oe_bigint_sub_i(self, other);
		default:
			break;
	}
	return 1;
}

int oe_bigint_sub(oe_bigint_t *self, oe_bigint_t *other) {
	uint8_t signs = (self->sign << 1) | other->sign;
	
	switch (signs) {
		case 0b00:
			return oe_bigint_sub_i(self, other);
		case 0b11:
			return oe_bigint_sub_i(self, other);
		case 0b01: // +/-
		case 0b10: // -/+
			return oe_bigint_add_i(self, other);
		default:
			break;
	}
	return 1;
}

int oe_bigint_add2(oe_bigint_t *self, uint32_t other) {
	int need_resize = 0;

	if (self->len && self->parts[self->len - 1] + other > 0xffffffff)
		need_resize = 1;
	if (!self->len)
		need_resize = 1;
	if (need_resize && self->alloc_len < self->len + 1) {
		size_t new_len = self->alloc_len + 1;
		new_len = NORMALIZE_LEN(new_len);

		int64_t *tmp = realloc(self->parts, sizeof(int64_t) * new_len);
		if (!tmp)
			return 1;
		self->parts = tmp;
		for (size_t i = self->alloc_len; i < new_len; i++)
			self->parts[i] = 0;
		self->alloc_len = new_len;
	}
	if (need_resize)
		self->len++;
	self->parts[0] += other;

	for (size_t i = 0; i < self->len - 1; i++) {
		self->parts[i + 1] += self->parts[i] >> 32;
		self->parts[i] &= 0xFFFFFFFF;
	}
	while (self->len && !self->parts[self->len - 1])
		self->len--;	
	return 0;
}

int oe_bigint_sub2(oe_bigint_t *self, uint32_t other) {
	if (self->len == 1 && self->parts[0] < other)
		return 1;
	self->parts[0] -= (int64_t)other;

	size_t i = 0;
	while (i < self->len - 1 && self->parts[i] < 0) {
		self->parts[i + 1]--;
		self->parts[i] = UINT32_MAX - (-self->parts[i]) + 1;
		i++;
	}

	while (self->len && !self->parts[self->len - 1])
		self->len--;	

	return 0;
}

int oe_bigint_lshift_bit(oe_bigint_t *self, size_t n) {
	size_t parts_to_add = (n + 31) / 32;

	if (self->len + parts_to_add > self->alloc_len) {
		size_t new_len = self->len + parts_to_add;
		new_len = NORMALIZE_LEN(new_len);
			
		int64_t *tmp = realloc(self->parts, sizeof(int64_t) * new_len);
		if (!tmp)
			return 1;
		self->parts = tmp;
		for (size_t i = self->alloc_len; i < new_len; i++)
			self->parts[i] = 0;
		self->alloc_len = new_len;
	}
	oe_bigint_lshift_4byte(self, n / 32);

	n = n % 32;
	if (!n)
		return 0;
	self->len++;
	
	for (size_t i = self->len; i > 1; i--) {
		uint32_t left = self->parts[i - 1];
		uint32_t right = self->parts[i - 2];

		left |= right >> (32 - n - 1);

		self->parts[i - 1] = left;
		self->parts[i - 2] = right;
	}

	while (self->len && !self->parts[self->len - 1])
		self->len--;	
	return 0;
}

int oe_bigint_lshift_4byte(oe_bigint_t *self, size_t n) {
	if (!n)
		return 0;

	if (self->len + n > self->alloc_len) {
		size_t new_len = self->len + n;
		new_len = NORMALIZE_LEN(new_len);
		
		int64_t *tmp = realloc(self->parts, sizeof(int64_t) * new_len);
		if (!tmp)
			return 1;
		self->parts = tmp;
		for (size_t i = self->alloc_len; i < new_len; i++)
			self->parts[i] = 0;
		self->alloc_len = new_len;
	}

	for (size_t i = self->len; i > 0; i--)
		self->parts[(i - 1) + n] = self->parts[i - 1];
	for (size_t i = 0; i < n; i++)
		self->parts[i] = 0;
	self->len += n;
	return 0;
}

int oe_bigint_rshift_bit(oe_bigint_t *self, size_t n) {
	oe_bigint_rshift_4byte(self, n / 32);
	n = n % 32;
	if (!n)
		return 0;
	
	for (size_t i = 0; i < self->len; i++) {
		self->parts[i] >>= n;
		if (i < self->len - 1) {
			uint64_t mask = ~(0xFFFFFFFF << n);
			self->parts[i] |= (self->parts[i + 1] & mask) << (32 - n);
		}
	}
	while (self->len && !self->parts[self->len - 1])
		self->len--;	
	return 0;
}
int oe_bigint_rshift_4byte(oe_bigint_t *self, size_t n) {
	if (!n)
		return 0;
	if (n > self->len) {
		self->len = 0;
		return 0;
	}

	size_t current = 0;
	for (size_t i = n; i < self->len; i++) {
		self->parts[current] = self->parts[i];
		current++;
	}
	self->len -= n;
	while (self->len && !self->parts[self->len - 1])
		self->len--;
	return 0;
}

int oe_bigint_cmp(oe_bigint_t *self, oe_bigint_t *other) {
	if (self->len == 0 && other->len == 0)
		return 0;
	if (self->sign < other->sign)
		return 1;
	if (self->sign > other->sign)
		return -1;
	int ret = 0;
	if (self->len > other->len)
		ret = 1;
	else if (self->len < other->len)
		ret = -1;
	else {
		size_t i = self->len;
		while (i > 0) {
			if (self->parts[i - 1] > other->parts[i - 1]) {
				ret = 1;
				break;
			}
			else if (self->parts[i - 1] < other->parts[i - 1]) {
				ret = -1;
				break;
			}
			i--;
		}
	}
	if (self->sign)
		ret = -ret;
	return ret;
}

int oe_bigint_and(oe_bigint_t *self, oe_bigint_t *self) {
	if (self->len <= other->len) {
		for (size_t i = 0; i < self->len; i++)
			self->parts[i] &= other->parts[i];
	}
	if (self->len > other->len) {
		for (size_t i = 0; i < other->len; i++)
			self->parts[i] &= other->parts[i];
		self->len = other->len;
	}
	while (self->len && !self->parts[self->len - 1])
		self->len--;
	return 0;
}

int oe_bigint_is_zero(oe_bigint_t *self) {
	return self->len == 0;
}

int oe_bigint_is_even(oe_bigint_t *self) {
	return self->len == 0 || (self->parts[0] & 1) == 0;
}

// moduleo for every sign -> a - b*trunc(a/b) (c style) trunc(-1.2) == -1 trunc(1.2) == 1
int oe_bigint_divmod_uu(oe_bigint_t *self, oe_bigint_t *other, oe_bigint_t *mod_res) {
	if (oe_bigint_is_zero(other))
		return 1;
	int cmp = oe_bigint_cmp(self, other);
	if (cmp == 0)
	return 0;
}

// !TODO add set_sign(1/0) set_pos, set_neg, invert_sign, get_sign
