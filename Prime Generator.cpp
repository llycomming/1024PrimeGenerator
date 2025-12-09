#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define BITS 1024
#define BYTES (BITS / 8)  // 128字节
#define MILLER_RABIN_TESTS 40  // Miller-Rabin测试次数

typedef struct {
    unsigned char data[BYTES];  // 大端存储: data[0]为最高有效字节
} BigInt;

// 打印大整数
void printBigInt(BigInt *n) {
    for (int i = 0; i < BYTES; i++) {
        printf("%02x", n->data[i]);
        if ((i + 1) % 16 == 0) printf("\n");
    }
    if (BYTES % 16 != 0) printf("\n");
}

// 大数置零
void bigIntZero(BigInt *n) {
    for (int i = 0; i < BYTES; i++) {
        n->data[i] = 0;
    }
}

// 大数置1
void bigIntOne(BigInt *n) {
    bigIntZero(n);
    n->data[BYTES - 1] = 1;
}

// 设置大数为指定值
void bigIntSetValue(BigInt *n, unsigned long value) {
    bigIntZero(n);
    for (int i = BYTES - 1; i >= 0 && value; i--) {
        n->data[i] = value & 0xFF;
        value >>= 8;
    }
}

// 大数比较: 返回1(a>b), 0(a==b), -1(a<b)
int bigIntCompare(BigInt *a, BigInt *b) {
    for (int i = 0; i < BYTES; i++) {
        if (a->data[i] != b->data[i]) {
            return (a->data[i] > b->data[i]) ? 1 : -1;
        }
    }
    return 0;
}

// 大数复制
void bigIntCopy(BigInt *dest, BigInt *src) {
    for (int i = 0; i < BYTES; i++) {
        dest->data[i] = src->data[i];
    }
}

// 大数加法: res = a + b
void bigIntAdd(BigInt *res, BigInt *a, BigInt *b) {
    unsigned int carry = 0;
    for (int i = BYTES - 1; i >= 0; i--) {
        unsigned int sum = a->data[i] + b->data[i] + carry;
        res->data[i] = sum & 0xFF;
        carry = sum >> 8;
    }
}

// 大数减法: res = a - b (假设a >= b)
void bigIntSubtract(BigInt *res, BigInt *a, BigInt *b) {
    int borrow = 0;
    for (int i = BYTES - 1; i >= 0; i--) {
        int diff = a->data[i] - b->data[i] - borrow;
        borrow = (diff < 0) ? 1 : 0;
        res->data[i] = (diff + 256) & 0xFF;
    }
}

// 左移n位（乘以2^n）
void bigIntLeftShift(BigInt *res, BigInt *n, int shift) {
    BigInt temp;
    bigIntCopy(&temp, n);
    bigIntZero(res);
    
    int byteShift = shift / 8;
    int bitShift = shift % 8;
    
    if (byteShift >= BYTES) {
        return; // 结果为0
    }
    
    // 先进行位移
    for (int i = BYTES - 1; i >= byteShift; i--) {
        if (i - byteShift >= 0) {
            unsigned char byte = temp.data[i - byteShift];
            res->data[i] = (byte << bitShift);
            if (bitShift > 0 && i > byteShift && i - byteShift - 1 >= 0) {
                res->data[i] |= (temp.data[i - byteShift - 1] >> (8 - bitShift));
            }
        }
    }
}

// 右移n位（除以2^n）
void bigIntRightShift(BigInt *res, BigInt *n, int shift) {
    BigInt temp;
    bigIntCopy(&temp, n);
    bigIntZero(res);
    
    int byteShift = shift / 8;
    int bitShift = shift % 8;
    
    if (byteShift >= BYTES) {
        return; // 结果为0
    }
    
    // 先进行位移
    for (int i = 0; i < BYTES - byteShift; i++) {
        unsigned char byte = temp.data[i + byteShift];
        res->data[i] = (byte >> bitShift);
        if (bitShift > 0 && i + byteShift + 1 < BYTES) {
            res->data[i] |= (temp.data[i + byteShift + 1] << (8 - bitShift));
        }
    }
}

// 高效的大数取模: res = a mod m
void bigIntMod(BigInt *res, BigInt *a, BigInt *m) {
    if (bigIntCompare(m, a) > 0) {
        bigIntCopy(res, a);
        return;
    }
    
    BigInt zero;
    bigIntZero(&zero);
    if (bigIntCompare(m, &zero) == 0) {
        bigIntZero(res);
        return;
    }
    
    BigInt tempA;
    bigIntCopy(&tempA, a);
    
    // 找到最高有效位
    int a_MSB = -1, m_MSB = -1;
    for (int i = 0; i < BYTES; i++) {
        if (tempA.data[i] != 0) {
            for (int j = 7; j >= 0; j--) {
                if (tempA.data[i] & (1 << j)) {
                    a_MSB = i * 8 + j;
                    break;
                }
            }
            if (a_MSB != -1) break;
        }
    }
    
    for (int i = 0; i < BYTES; i++) {
        if (m->data[i] != 0) {
            for (int j = 7; j >= 0; j--) {
                if (m->data[i] & (1 << j)) {
                    m_MSB = i * 8 + j;
                    break;
                }
            }
            if (m_MSB != -1) break;
        }
    }
    
    if (m_MSB == -1) { // m为0
        bigIntZero(res);
        return;
    }
    
    if (a_MSB < m_MSB) {
        bigIntCopy(res, a);
        return;
    }
    
    int shift = a_MSB - m_MSB;
    
    while (bigIntCompare(&tempA, m) >= 0 && bigIntCompare(&tempA, &zero) != 0) {
        BigInt tempMShifted;
        bigIntCopy(&tempMShifted, m);
        bigIntLeftShift(&tempMShifted, &tempMShifted, shift);
        
        // 确保移位后的数不超过tempA
        while (bigIntCompare(&tempMShifted, &tempA) > 0 && shift > 0) {
            shift--;
            bigIntCopy(&tempMShifted, m);
            bigIntLeftShift(&tempMShifted, &tempMShifted, shift);
        }
        
        if (shift < 0) break;
        
        bigIntSubtract(&tempA, &tempA, &tempMShifted);
        
        // 重新计算shift
        a_MSB = -1;
        for (int i = 0; i < BYTES && a_MSB == -1; i++) {
            if (tempA.data[i] != 0) {
                for (int j = 7; j >= 0 && a_MSB == -1; j--) {
                    if (tempA.data[i] & (1 << j)) {
                        a_MSB = i * 8 + j;
                        break;
                    }
                }
            }
        }
        
        if (a_MSB == -1) break; // tempA为0
        if (a_MSB < m_MSB) break; // 余数小于除数
        shift = a_MSB - m_MSB;
    }
    
    bigIntCopy(res, &tempA);
}

// 大数乘法: res = a * b
void bigIntMultiply(unsigned char res[], BigInt *a, BigInt *b) {
    // 初始化结果数组
    for (int i = 0; i < 2 * BYTES; i++) {
        res[i] = 0;
    }
    
    // 标准乘法算法，使用临时数组避免溢出
    unsigned int temp[2 * BYTES] = {0}; // 使用更大的临时数组
    
    // 标准乘法算法
    for (int i = BYTES - 1; i >= 0; i--) {
        for (int j = BYTES - 1; j >= 0; j--) {
            unsigned int product = (unsigned int)a->data[i] * (unsigned int)b->data[j];
            int pos = (BYTES - 1 - i) + (BYTES - 1 - j); // 从低位开始计算位置
            pos = 2 * BYTES - 1 - pos; // 转换为大端序位置
            temp[pos] += product;
        }
    }
    
    // 处理进位
    for (int i = 2 * BYTES - 1; i >= 0; i--) {
        if (temp[i] >= 256) {
            if (i > 0) {
                temp[i - 1] += temp[i] >> 8;
            }
            temp[i] &= 0xFF;
        }
    }
    
    // 将结果复制到res
    for (int i = 0; i < 2 * BYTES; i++) {
        res[i] = (unsigned char)(temp[i] & 0xFF);
    }
}

// 高效的大数模乘: res = (a * b) mod m
void bigIntModMultiply(BigInt *res, BigInt *a, BigInt *b, BigInt *m) {
    unsigned char product[2 * BYTES];
    bigIntMultiply(product, a, b);
    
    // 将乘积转换为BigInt
    BigInt fullProduct;
    // 由于我们的BigInt只有128字节，我们使用逐位算法
    BigInt accumulator;
    bigIntZero(&accumulator);
    
    // 逐位实现模乘：res = a * b (mod m)
    // 使用重复加法和模运算
    BigInt temp_a;
    bigIntCopy(&temp_a, a);
    
    for (int bit = 0; bit < BYTES * 8; bit++) {
        int byte_idx = bit / 8;
        int bit_idx = bit % 8;
        if (byte_idx < BYTES && (b->data[BYTES - 1 - byte_idx] & (1 << bit_idx))) {
            BigInt temp_add;
            bigIntAdd(&temp_add, &accumulator, &temp_a);
            bigIntMod(&accumulator, &temp_add, m);
        }
        
        // temp_a *= 2
        BigInt temp_dbl;
        bigIntAdd(&temp_dbl, &temp_a, &temp_a);
        bigIntMod(&temp_a, &temp_dbl, m);
    }
    
    bigIntCopy(res, &accumulator);
}

// 模幂运算: res = base^exp mod modulus
void modExp(BigInt *res, BigInt *base, BigInt *exp, BigInt *modulus) {
    BigInt result;
    bigIntOne(&result);
    
    BigInt baseMod;
    bigIntMod(&baseMod, base, modulus);
    
    BigInt expCopy;
    bigIntCopy(&expCopy, exp);
    
    BigInt zero;
    bigIntZero(&zero);
    
    // 重复平方法
    while (bigIntCompare(&expCopy, &zero) > 0) {
        // 如果当前最低位为1
        if (expCopy.data[BYTES - 1] & 1) {
            BigInt temp;
            bigIntModMultiply(&temp, &result, &baseMod, modulus);
            bigIntCopy(&result, &temp);
        }
        
        // 指数右移一位
        unsigned char carry = 0;
        for (int i = BYTES - 1; i >= 0; i--) {
            unsigned char next_carry = expCopy.data[i] & 1;
            expCopy.data[i] = (expCopy.data[i] >> 1) | (carry ? 0x80 : 0);
            carry = next_carry;
        }
        
        // 基数平方
        BigInt temp;
        bigIntModMultiply(&temp, &baseMod, &baseMod, modulus);
        bigIntCopy(&baseMod, &temp);
    }
    
    bigIntCopy(res, &result);
}

// 生成随机1024位奇数
void generateRandomOdd(BigInt *num) {
    for (int i = 0; i < BYTES; i++) {
        // 修复：正确生成随机字节
        num->data[i] = rand() & 0xFF;
    }
    num->data[0] |= 0x80;       // 确保最高位为1 (保证是1024位)
    num->data[BYTES - 1] |= 0x01; // 确保最低位为1 (保证是奇数)
}

// 分解 n-1 = 2^s * d
void factorNMinusOne(BigInt *n, BigInt *d, unsigned long *s) {
    BigInt tempZero, one;
    bigIntZero(&tempZero);
    bigIntOne(&one);
    
    bigIntSubtract(d, n, &one);
    
    *s = 0;
    
    // 当d为偶数时循环
    while ((d->data[BYTES - 1] & 1) == 0 && bigIntCompare(d, &tempZero) != 0) {
        // 大整数右移1位（除以2）
        unsigned char carry = 0;
        for (int i = BYTES - 1; i >= 0; i--) {
            unsigned char next_carry = d->data[i] & 1;
            d->data[i] = (d->data[i] >> 1) | (carry ? 0x80 : 0);
            carry = next_carry;
        }
        
        (*s)++;
    }
}

// Miller-Rabin素性测试
int millerRabinTest(BigInt *n, int k) {
    BigInt tempZero, one, two;
    bigIntZero(&tempZero);
    bigIntOne(&one);
    bigIntSetValue(&two, 2);
    
    if (bigIntCompare(n, &tempZero) <= 0) return 0;
    if (bigIntCompare(n, &one) == 0) return 0;
    if (bigIntCompare(n, &two) == 0) return 1;
    
    // 检查偶数
    if ((n->data[BYTES - 1] & 1) == 0) {
        return (bigIntCompare(n, &two) == 0) ? 1 : 0;
    }
    
    BigInt d;
    unsigned long s = 0;
    factorNMinusOne(n, &d, &s);
    
    // 进行k次测试
    for (int i = 0; i < k; i++) {
        // 随机生成基数a: 2 ≤ a ≤ n-2
        BigInt a, nMinusOne, lowerBound;
        bigIntSubtract(&nMinusOne, n, &one);
        bigIntSetValue(&lowerBound, 2);
        
        do {
            generateRandomOdd(&a);
            bigIntMod(&a, &a, n);
        } while (bigIntCompare(&a, &lowerBound) < 0 || bigIntCompare(&a, &nMinusOne) >= 0);
        
        // 计算x = a^d mod n
        BigInt x;
        modExp(&x, &a, &d, n);
        
        // 如果x == 1 或 x == n-1，继续下一次测试
        if (bigIntCompare(&x, &one) == 0 || bigIntCompare(&x, &nMinusOne) == 0) {
            continue;
        }
        
        int continueTest = 0;
        for (unsigned long r = 1; r < s; r++) {
            // x = x^2 mod n
            BigInt temp;
            bigIntModMultiply(&temp, &x, &x, n);
            bigIntCopy(&x, &temp);
            if (bigIntCompare(&x, &nMinusOne) == 0) {
                continueTest = 1;
                break;
            }
        }
        
        if (!continueTest) {
            return 0; // 复合数
        }
    }
    
    return 1; // 可能是素数
}

int main() {
    srand((unsigned int)time(NULL));  // 初始化随机种子
    
    BigInt candidate;
    int attempts = 0;
    clock_t start = clock();
    
    printf("开始生成1024位大素数...\n");
    
    const int MAX_ATTEMPTS = 100000;  // 设置最大尝试次数防止死循环
    
    do {
        generateRandomOdd(&candidate);
        attempts++;
        
        // 每1000次尝试打印进度
        // if (attempts % 1000 == 0) {
        printf("已尝试 %d 次, 继续搜索...\n", attempts);
        // }
        
        // 防止无限循环
        if (attempts >= MAX_ATTEMPTS) {
            printf("达到最大尝试次数限制，退出搜索\n");
            return 1;
        }
    } while (!millerRabinTest(&candidate, MILLER_RABIN_TESTS));
    
    clock_t end = clock();
    double time_spent = (double)(end - start) / CLOCKS_PER_SEC;
    
    printf("\n成功在 %d 次尝试后找到1024位素数 (耗时 %.2f 秒):\n", attempts, time_spent);
    printBigInt(&candidate);
    
    return 0;
}
