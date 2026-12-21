"""Exercise new command entry points, using tiny deterministic P3 inputs."""
import os, pathlib, subprocess, sys, tempfile
app = sys.argv[1]
def run(*args, code=0):
    p = subprocess.run([app, *map(str,args)], capture_output=True, text=True, timeout=30)
    if p.returncode != code:
        raise AssertionError((args,p.returncode,p.stdout,p.stderr))
    return p.stdout
with tempfile.TemporaryDirectory() as tmp:
    p=pathlib.Path(tmp); src=p/'input'; src.mkdir(); img=src/'tiny.ppm'
    img.write_text('P3\n2 1\n255\n230 20 1 0 0 255\n',encoding='ascii')
    recipe=p/'recipe.pfr'; recipe.write_text('PIXELFORGE-RECIPE 1\n1 brightness=40\n0 gray\n1 invert\n')
    output=p/'result.ppm'; run('recipe-edit',img,output,recipe)
    assert 'RGB=0,195,214 HEX=#00C3D6' in run('inspect',output,0,0)
    assert 'Accumulated=' in run('inspect',img,0,0,'sharpen')
    run('inspect',img,2,0,code=1); run('inspect',img,'1x',0,code=1)
    run('recipe-edit',img,output,recipe,code=1)
    run('recipe-batch',src,p/'batch',recipe)
    assert (p/'batch'/'tiny.png').is_file()
    run('queue',p/'queue','ppm',recipe,img,img,p/'missing.png',code=2)
    assert (p/'queue'/'tiny.ppm').is_file() and (p/'queue'/'tiny-2.ppm').is_file()
    saved=p/'récipe.pfr'; run('recipe-save',saved,'gray','brightness=+10')
    assert saved.read_bytes()==b'PIXELFORGE-RECIPE 1\n1 gray\n1 brightness=+10\n'
    run('recipe-save',saved,'invert',code=1)
    run('recipe-edit',img,p/'saved.ppm',saved)
    run('recipe-save',p/'invalid.pfr','blur=999',code=1); assert not (p/'invalid.pfr').exists()
    invalid_dir=p/'not-directory'; invalid_dir.write_text('preserve')
    assert '0 succeeded, 2 failed, 0 cancelled.' in run('queue',invalid_dir,'png',recipe,img,img,code=2)
    assert invalid_dir.read_text()=='preserve'
    bad=p/'bad.pfr'; bad.write_text('PIXELFORGE-RECIPE 9\n1 gray\n')
    run('recipe-edit',img,p/'bad.ppm',bad,code=1); assert not (p/'bad.ppm').exists()
    # PF-055: an earlier job must not manufacture a later initially missing input.
    exact=p/'exact'; exact.mkdir(); source=exact/'source'; source.mkdir(); exports=exact/'exports'; exports.mkdir()
    same=source/'same.ppm'; same.write_bytes(b'P3\n1 1\n255\n10 20 30\n')
    original=same.read_bytes(); inv=exact/'invert.pfr'; inv.write_text('PIXELFORGE-RECIPE 1\n1 invert\n')
    generated=exports/'same.ppm'; assert not generated.exists()
    log=run('queue',exports,'ppm',inv,same,generated,code=2)
    assert '1 succeeded, 1 failed, 0 cancelled.' in log and 'initial queue assessment' in log
    assert 'RGB=245,235,225 HEX=#F5EBE1' in run('inspect',generated,0,0)
    assert not (exports/'same-2.ppm').exists() and same.read_bytes()==original
    # Symlink creation is not universally available on Windows without additional
    # privileges. The portable lexical-alias case is covered in forge_r2.
    if sys.platform.startswith('linux'):
        target=exact/'physical'; target.mkdir(); alias=exact/'linked-exports'; alias.symlink_to(target,target_is_directory=True)
        future=source/'future.ppm'; future.symlink_to(target/'same.ppm')
        assert not future.exists() and future.is_symlink()
        log=run('queue',alias,'ppm',inv,same,target/'same.ppm',future,alias/'same.ppm',code=2)
        assert '1 succeeded, 3 failed, 0 cancelled.' in log
        assert set(x.name for x in target.iterdir())=={'same.ppm'} and future.is_symlink()
        assert 'RGB=245,235,225 HEX=#F5EBE1' in run('inspect',target/'same.ppm',0,0)
        valid_link=source/'valid-link.ppm'; valid_link.symlink_to(same)
        hardlink=source/'valid-hardlink.ppm'; os.link(same,hardlink)
        log=run('queue',source,'ppm',inv,same,valid_link,hardlink,code=0)
        assert '3 succeeded, 0 failed, 0 cancelled.' in log
        assert valid_link.is_symlink() and hardlink.samefile(same) and same.read_bytes()==original
        for name in ['same-2.ppm','valid-link-2.ppm','valid-hardlink-2.ppm']:
            assert 'RGB=245,235,225 HEX=#F5EBE1' in run('inspect',source/name,0,0)
        print('PF-055 Linux symlink and hard-link alias checks passed.')
    else:
        print('PF-055 Linux symlink/hard-link checks skipped on this platform.')
print('Forge CLI integration passed.')
