"""The three OpenCV calls heads.py needs, on numpy and scipy, for a Python without OpenCV (its workers died on the import and
the pool restarted them for ever). Same conventions as cv2; matchTemplate is TM_SQDIFF with a mask, done with FFTs."""
import numpy as np
from scipy import fft as _fft
INTER_LINEAR = 1; BORDER_CONSTANT = 0; TM_SQDIFF = 0
def getRotationMatrix2D(c, ang, s):
    a = np.deg2rad(ang); al, be = s * np.cos(a), s * np.sin(a)
    return np.array([[al, be, (1 - al) * c[0] - be * c[1]], [-be, al, be * c[0] + (1 - al) * c[1]]], np.float64)
def warpAffine(src, M, size, flags=1, borderMode=0, borderValue=0):
    """only where the picture lands is worked out: the canvases here are mostly empty"""
    from scipy.ndimage import affine_transform
    W, H = size; s = src if src.ndim == 3 else src[..., None]; h, w = s.shape[:2]; o = np.zeros((H, W, s.shape[2]), np.float32)
    c = np.asarray(M) @ np.array([[-1, w, -1, w], [-1, -1, h, h], [1, 1, 1, 1]], np.float64)
    x0, y0 = max(0, int(np.floor(c[0].min()))), max(0, int(np.floor(c[1].min()))); x1, y1 = min(W, int(np.ceil(c[0].max())) + 1), min(H, int(np.ceil(c[1].max())) + 1)
    if x1 > x0 and y1 > y0:
        A = np.linalg.inv(np.vstack([M, [0, 0, 1]])); R = [[A[1, 1], A[1, 0]], [A[0, 1], A[0, 0]]]; off = [A[1, 2] + A[1, 1] * y0 + A[1, 0] * x0, A[0, 2] + A[0, 1] * y0 + A[0, 0] * x0]
        for k in range(s.shape[2]): affine_transform(s[..., k], R, off, (y1 - y0, x1 - x0), output=o[y0:y1, x0:x1, k], order=1, mode="grid-constant", cval=0.)
    return o if src.ndim == 3 else o[..., 0]
_T = {}; _I = [None, None]
def matchTemplate(I, T, method, mask=None):
    H, W = I.shape[:2]; h, w = T.shape[:2]; n = (_fft.next_fast_len(H), _fft.next_fast_len(W, True))
    if _I[0] is not I or _I[2] != n:
        J = I.astype(np.float32); _I[:] = [I, (_fft.rfft2(J, n, axes=(0, 1)), _fft.rfft2((J * J).sum(2), n)), n]
    k = (id(T), n); q = _T.get(k)
    if q is None or q[0] is not T:
        m2 = (mask[..., 0] if mask.ndim == 3 else mask).astype(np.float32) ** 2
        if len(_T) > 4000: _T.clear()
        q = _T[k] = (T, np.conj(_fft.rfft2(T * m2[..., None], n, axes=(0, 1))), np.conj(_fft.rfft2(m2, n)), float((T * T * m2[..., None]).sum()))
    F, F2 = _I[1]; r = _fft.irfft2(F2 * q[2] - 2 * (F * q[1]).sum(2), n)[:H - h + 1, :W - w + 1]
    return np.maximum(r + q[3], 0).astype(np.float32)
