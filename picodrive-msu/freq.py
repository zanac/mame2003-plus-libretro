import array,sys,numpy as np
a=np.array(array.array('h',open(sys.argv[1],'rb').read()[44:]),dtype=float)[0::2]
seg=a[44100*3:44100*5]
if len(seg)==0 or np.abs(seg).max()==0: print(sys.argv[1],'silent'); sys.exit()
f=np.fft.rfftfreq(len(seg),1/44100); s=np.abs(np.fft.rfft(seg))
print(sys.argv[1],'peak',int(np.abs(seg).max()),'dominant Hz',round(f[s.argmax()],1))
