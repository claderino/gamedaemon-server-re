import capstone, sys
raw=open(r'C:\serverside_re\game\analysis\mem\image.raw','rb').read()
rva=int(sys.argv[1],16); n=int(sys.argv[2]) if len(sys.argv)>2 else 200
md=capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
for i in md.disasm(raw[rva:rva+n],0x7ff78b0c0000+rva):
    print('%08x  %-24s %s' % (i.address & 0xffffffff, i.bytes.hex(), i.mnemonic+' '+i.op_str))
