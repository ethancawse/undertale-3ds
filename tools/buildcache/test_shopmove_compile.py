"""ARM fixtures for the exact layout-call operand adapter."""
from pathlib import Path
import subprocess,sys,tempfile,unittest
sys.path.insert(0,str(Path(__file__).resolve().parent))
import shopmove_compile as adapter
from devkit_tools import arm_tools

class CallOperand(unittest.TestCase):
    def object(self,root,caller='lyWantTwo',calls=1,branch='bl'):
        source=root/'fixture.s';out=root/'fixture.o'
        source.write_text('.syntax unified\n.arm\n.section .text.layout,"ax",%progbits\n'
          '.global '+caller+'\n.type '+caller+',%function\n'+caller+':\n'+
          (' '+branch+' lyWantPlaces18\n')*calls+' bx lr\n.size '+caller+',.-'+caller+'\n'
          '.type untouched,%function\nuntouched:\n bl lyWantPlaces18\n bx lr\n.size untouched,.-untouched\n'
          '.section .text.helper,"ax",%progbits\n.type lyWantPlaces18,%function\n'
          'lyWantPlaces18:\n bx lr\n.size lyWantPlaces18,.-lyWantPlaces18\n'
          '.section .text.shopmove,"ax",%progbits\n.global CtrShopmove_places\n.type CtrShopmove_places,%function\n'
          'CtrShopmove_places:\n b lyWantPlaces18\n.size CtrShopmove_places,.-CtrShopmove_places\n'
          '.type lyTake.isra.0,%function\nlyTake.isra.0:\n bx lr\n.size lyTake.isra.0,.-lyTake.isra.0\n'
          '.type leaseTest,%function\nleaseTest:\n bl CtrShopmove_takeBase\n bx lr\n.size leaseTest,.-leaseTest\n',encoding='utf-8')
        subprocess.run([arm_tools('gcc')[0],'-marm','-c',source,'-o',out],check=True,stdin=subprocess.DEVNULL,timeout=20)
        return out.read_bytes()

    def test_one_call_only_and_inverse_contract(self):
        with tempfile.TemporaryDirectory(prefix='shopmove-adapter-') as td:
            data=self.object(Path(td));patched,receipt=adapter.rewrite(data)
            a,b=adapter.inventory(data),adapter.inventory(patched)
            self.assertEqual(a[6],b[6])
            changed=[i for i,(x,y) in enumerate(zip(a[4],b[4])) if x!=y]
            self.assertEqual(len(changed),1)
            alias=b[4][changed[0]]
            self.assertEqual(b[5][alias[0]:].split(b'\0',1)[0],b'CtrShopmove_takeBase')
            clone=[s for s in a[4] if a[5][s[0]:].split(b'\0',1)[0]==b'lyTake.isra.0'][0]
            self.assertEqual(alias[1:3],clone[1:3]);self.assertEqual(alias[5],clone[5])
            self.assertEqual(receipt['changed_relocations'],1)
            self.assertEqual(sum(e[4]==adapter.TARGET for e in b[7]),1)
            self.assertEqual(sum(e[4]=='lyWantPlaces18' and e[6]==['untouched'] for e in b[7]),1)
            with self.assertRaises(AssertionError):adapter.rewrite(patched)

    def test_missing_ambiguous_conditional_and_wrong_caller_refused(self):
        with tempfile.TemporaryDirectory(prefix='shopmove-adapter-') as td:
            for caller,calls,branch in [('lyWantTwo',0,'bl'),('lyWantTwo',2,'bl'),('wrong',1,'bl'),('lyWantTwo',1,'blne')]:
                with self.subTest(caller=caller,calls=calls,branch=branch):
                    with self.assertRaises(AssertionError):adapter.rewrite(self.object(Path(td),caller,calls,branch))

if __name__=='__main__':unittest.main()
