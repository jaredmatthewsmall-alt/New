#!/usr/bin/env python3
"""Builds Pillar's picture-upscaling model (resources/models/upscale-x4.xml/.bin) for OpenVINO.

The network is Real-ESRGAN's compact general model, realesr-general-x4v3 (SRVGGNetCompact,
BSD-3-Clause, https://github.com/xinntao/Real-ESRGAN):
  conv 3→64, PReLU, 32 × (conv 64→64, PReLU), conv 64→48, pixel shuffle ×4, plus the input
  enlarged ×4 (nearest).
The weights are read from the released .pth file without PyTorch, the network is built with
OpenVINO's own operations, checked against a NumPy version of the same network, and saved in FP16.

  pip install openvino numpy
  curl -LO https://github.com/xinntao/Real-ESRGAN/releases/download/v0.2.5.0/realesr-general-x4v3.pth
  python tools/make_upscale_model.py realesr-general-x4v3.pth resources/models
Input: float RGB 0..1, [1, 3, H, W]. Output: [1, 3, 4H, 4W].
"""
import io, pickle, sys, zipfile, os
import numpy as np


def load_pth(path):
    """A PyTorch checkpoint is a zip: data.pkl describes the tensors, data/<n> holds their bytes."""
    z = zipfile.ZipFile(path)
    prefix = z.namelist()[0].split('/')[0]
    dtypes = {'FloatStorage': np.float32, 'HalfStorage': np.float16, 'DoubleStorage': np.float64}

    class Storage:
        def __init__(self, key, dtype):
            self.data = np.frombuffer(z.read(f'{prefix}/data/{key}'), dtype=dtype)

    def rebuild(storage, offset, size, stride, *args):
        n = int(np.prod(size)) if size else 1
        if not size:
            return storage.data[offset:offset + 1].reshape(())
        a = np.lib.stride_tricks.as_strided(storage.data[offset:], shape=size,
                                            strides=[s * storage.data.itemsize for s in stride])
        return np.array(a[:n].copy() if False else a)

    class U(pickle.Unpickler):
        def find_class(self, mod, name):
            if name == '_rebuild_tensor_v2':
                return rebuild
            if name == 'OrderedDict':
                import collections
                return collections.OrderedDict
            if name in dtypes:
                return name
            if name == '_rebuild_parameter':
                return lambda t, *a: t
            raise pickle.UnpicklingError(f'{mod}.{name}')

        def persistent_load(self, pid):
            _, typ, key, _loc, _n = pid
            return Storage(key, dtypes[typ])

    obj = U(io.BytesIO(z.read(f'{prefix}/data.pkl'))).load()
    return obj.get('params', obj.get('params_ema', obj))


def layers(sd):
    """(weight, bias, prelu slope or None) for each conv, in order."""
    idx = sorted({int(k.split('.')[1]) for k in sd if k.startswith('body.')})
    out, i = [], 0
    while i < len(idx):
        k = idx[i]
        w, b = sd[f'body.{k}.weight'], sd[f'body.{k}.bias']
        slope = sd.get(f'body.{k + 1}.weight') if k + 1 in idx and sd[f'body.{k + 1}.weight'].ndim == 1 else None
        out.append((w.astype(np.float32), b.astype(np.float32), None if slope is None else slope.astype(np.float32)))
        i += 2 if slope is not None else 1
    return out


def reference(x, convs, scale=4):
    """The same network in NumPy (slow; for checking a small patch)."""
    out = x
    for w, b, slope in convs:
        n, c, h, wd = out.shape
        p = np.pad(out, ((0, 0), (0, 0), (1, 1), (1, 1)))
        cols = np.stack([p[:, :, dy:dy + h, dx:dx + wd] for dy in range(3) for dx in range(3)], axis=2)  # n c 9 h w
        out = np.einsum('ncthw,oct->nohw', cols, w.reshape(w.shape[0], w.shape[1], 9)) + b[None, :, None, None]
        if slope is not None:
            out = np.where(out >= 0, out, out * slope[None, :, None, None])
    n, c, h, wd = out.shape
    oc = c // (scale * scale)
    out = out.reshape(n, oc, scale, scale, h, wd).transpose(0, 1, 4, 2, 5, 3).reshape(n, oc, h * scale, wd * scale)
    return out + x.repeat(scale, axis=2).repeat(scale, axis=3)


def build(convs, scale=4):
    import openvino as ov
    import openvino.opset13 as ops
    x = ops.parameter([1, 3, -1, -1], np.float32, name='image')
    out = x
    for w, b, slope in convs:
        out = ops.convolution(out, ops.constant(w), [1, 1], [1, 1], [1, 1], [1, 1])
        out = ops.add(out, ops.constant(b.reshape(1, -1, 1, 1)))
        if slope is not None:
            out = ops.prelu(out, ops.constant(slope))
    out = ops.depth_to_space(out, 'depth_first', scale)  # PyTorch's PixelShuffle
    up = ops.interpolate(x, ops.constant(np.array([scale, scale], np.float32)), 'nearest', 'scales',
                         axes=ops.constant(np.array([2, 3], np.int64)), nearest_mode='floor',
                         coordinate_transformation_mode='asymmetric')
    out = ops.add(out, up, name='upscaled')
    return ov.Model([out], [x], 'pillar-upscale-x4')


def main():
    import openvino as ov
    src, dst = sys.argv[1], sys.argv[2]
    convs = layers(load_pth(src))
    print(f'{len(convs)} convolutions, {sum(w.size + b.size for w, b, _ in convs) / 1e6:.2f} M weights')
    model = build(convs)
    x = np.random.default_rng(1).random((1, 3, 24, 20), np.float32)
    got = ov.Core().compile_model(model, 'CPU', {'INFERENCE_PRECISION_HINT': 'f32'})(x)[0]
    want = reference(x, convs)
    err = float(np.abs(got - want).max())
    print(f'matches the NumPy network: max difference {err:.2e}')
    assert got.shape == (1, 3, 96, 80) and err < 1e-3
    os.makedirs(dst, exist_ok=True)
    ov.save_model(model, os.path.join(dst, 'upscale-x4.xml'), compress_to_fp16=True)
    print('saved', os.path.join(dst, 'upscale-x4.xml'))


if __name__ == '__main__':
    main()
