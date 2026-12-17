import sys, struct, os
class z:
    read = staticmethod(lambda n: open(os.path.join(sys.argv[1], n), 'rb').read())
ram = z.read('ram'); iop = z.read('iop_ram'); ee = z.read('ee'); iopcpu = z.read('iop_cpu')
w = lambda m, a: struct.unpack_from('<I', m, a)[0]
print('EE pc=%08X ra=%08X sp=%08X excecao=%d cota=%d' % (w(ee, 0), w(ee, 16 + 31 * 16), w(ee, 16 + 29 * 16), w(ee, 8), struct.unpack_from('<i', ee, 12)[0]))
est = {1: 'RUNNING', 2: 'SLEEPING', 3: 'WAITING', 4: 'SUSPENDED', 5: 'SUSP_WAIT', 6: 'SUSP_SLEEP', 7: 'ZOMBIE'}
print('estado do BIOS:', ' '.join('%X' % w(ram, 0x4000 + i * 4) for i in range(16)))
for i in range(256):
    t = struct.unpack_from('<14I', ram, 0x11000 + i * 56)
    if not t[0]: continue
    ctx = t[3]
    ra = w(ram, ctx + 31 * 16) if ctx and ctx < len(ram) - 0x2A0 else 0
    sp = w(ram, ctx + 29 * 16) if ctx and ctx < len(ram) - 0x2A0 else 0
    print('thread %d %-10s epc=%08X ra=%08X sp=%08X proc=%08X prio=%d/%d sema=%d wake=%d prox=%d' % (i + 1, est.get(t[2], t[2]), t[7], ra, sp, t[6], t[10], t[9], struct.unpack('<i', struct.pack('<I', t[11]))[0], t[12], t[1]))
for i in range(256):
    s = struct.unpack_from('<6I', ram, 0xE000 + i * 24)
    if s[0] and s[3]: print('semaforo', i, 'count', s[1], 'max', s[2], 'esperando', s[3], 'prox', s[4])
print('IOP pc=%08X ra=%08X' % (w(iopcpu, 0), w(iopcpu, 16 + 31 * 16)))
for nome in sys.argv[2:]:
    print('==', nome); print(z.read(nome).decode('latin1')[:3000])
