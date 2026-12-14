/* RM 的 dlsym：把调用者的返回地址作为 __dlsym 的第三个参数。
 *
 * __dlsym(void *p, const char *s, void *ra) 用 ra 定位调用者所在的 DSO。
 * ra = r16，第三个参数 = r23。r7 是 caller-saved，拿来跳转。
 */
.global dlsym
.hidden __dlsym
.type dlsym, @function
dlsym:
  mv r23, r16
  la r7, __dlsym
  jr r7
