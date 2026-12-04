/* 用于动态指令数对比的 no-op write：两侧运行库调用 rm_write 都不产生输出/系统调用 */
long rm_write(long fd, const void *buf, long len) { (void)fd; (void)buf; return len; }
