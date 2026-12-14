/* compiler-rt 的 __muldc3（C99 Annex G 复数乘法 NaN 恢复）。
 *
 * clang 对 _Complex double 的乘法会生成对 __muldc3 的调用（musl 的
 * cpow.c 就用到）；RM 没有 compiler-rt，这里按 compiler-rt 的算法补上。
 * 只有 ARCH=rm 会编译这个文件（src/complex/rm/）。
 */
#include <math.h>
#include <complex.h>

double _Complex __muldc3(double a, double b, double c, double d)
{
	double ac = a * c, bd = b * d;
	double ad = a * d, bc = b * c;
	double real = ac - bd;
	double imag = ad + bc;

	if (isnan(real) || isnan(imag)) {
		int recalc = 0;
		if (isinf(a) || isinf(b)) {
			a = copysign(isinf(a) ? 1.0 : 0.0, a);
			b = copysign(isinf(b) ? 1.0 : 0.0, b);
			if (isnan(c)) c = copysign(0.0, c);
			if (isnan(d)) d = copysign(0.0, d);
			recalc = 1;
		}
		if (isinf(c) || isinf(d)) {
			c = copysign(isinf(c) ? 1.0 : 0.0, c);
			d = copysign(isinf(d) ? 1.0 : 0.0, d);
			if (isnan(a)) a = copysign(0.0, a);
			if (isnan(b)) b = copysign(0.0, b);
			recalc = 1;
		}
		if (!recalc && (isinf(ac) || isinf(bd) || isinf(ad) || isinf(bc))) {
			if (isnan(a)) a = copysign(0.0, a);
			if (isnan(b)) b = copysign(0.0, b);
			if (isnan(c)) c = copysign(0.0, c);
			if (isnan(d)) d = copysign(0.0, d);
			recalc = 1;
		}
		if (recalc) {
			real = INFINITY * (a * c - b * d);
			imag = INFINITY * (a * d + b * c);
		}
	}
	return __builtin_complex(real, imag);
}
