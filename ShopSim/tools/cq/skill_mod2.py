# Модуль из регламента TZ_SKILL_Blender_UV_Texturing_ArenaAI.md (раздел 4), без изменений
import cv2
import numpy as np

def suppress_red_guide_leaks(img_rgb: np.ndarray) -> np.ndarray:
    """Переводит случайно оставшиеся ярко-красные пиксели Edge Guide в естественную глубокую тень паза."""
    out = img_rgb.copy()
    r = out[:, :, 0].astype(np.int16)
    g = out[:, :, 1].astype(np.int16)
    b = out[:, :, 2].astype(np.int16)
    red_leak = (r > 135) & ((r - np.maximum(g, b)) > 45)
    if np.any(red_leak):
        local_med = cv2.medianBlur(out, 9)
        out[red_leak] = (local_med[red_leak].astype(np.float32) * 0.55).astype(np.uint8)
    return out


def apply_uv_bleed(img_arr: np.ndarray, uv_mask: np.ndarray, erode_px: int = 1, bleed_px: int = 16) -> np.ndarray:
    """
    Срезает краевой ореол фона и растягивает валидные пиксели UV-островов наружу на bleed_px.
    Поддерживает как RGB (H, W, 3), так и одноканальные серые карты (H, W) без ошибки broadcast в OpenCV.
    """
    k3 = np.ones((3, 3), np.uint8)
    valid = (uv_mask > 127).astype(np.uint8)
    if erode_px > 0:
        eroded = cv2.erode(valid, k3, iterations=erode_px)
        recovered = cv2.dilate(eroded, k3, iterations=erode_px + 1)
        valid = np.where((valid == 1) & (recovered == 0), valid, eroded)

    out = img_arr.copy()
    is_2d = (out.ndim == 2)
    if is_2d:
        out = out[..., None]

    curr = valid.copy()
    ones_f = np.ones((3, 3), np.float32)
    for _ in range(bleed_px + erode_px):
        dil = cv2.dilate(curr, k3, iterations=1)
        ring = (dil == 1) & (curr == 0)
        if not np.any(ring):
            break
        w_sum = cv2.filter2D(curr.astype(np.float32), -1, ones_f)[..., None]
        c_sum = cv2.filter2D(out.astype(np.float32) * curr[..., None], -1, ones_f)
        # КРИТИЧНО: cv2.filter2D сжимает ось размера 1 у массива (H, W, 1) до (H, W)!
        if c_sum.ndim == 2:
            c_sum = c_sum[..., None]
        out[ring] = np.clip(c_sum[ring] / np.maximum(w_sum[ring], 1.0), 0, 255).astype(np.uint8)
        curr = dil

    return out[..., 0] if is_2d else out


def height_to_normal_and_roughness(
    height_gray: np.ndarray,
    uv_mask: np.ndarray,
    normal_strength: float = 2.8,
    base_roughness: float = 0.72,
    roughness_contrast: float = 0.26,
):
    """Генерирует tangent-space OpenGL Normal Map (+Y), Roughness Map и Gloss Map из карты высот."""
    h = apply_uv_bleed(height_gray, uv_mask, erode_px=1, bleed_px=16).astype(np.float32) / 255.0
    dx = cv2.Sobel(h, cv2.CV_32F, 1, 0, ksize=3) / 4.0
    dy = cv2.Sobel(h, cv2.CV_32F, 0, 1, ksize=3) / 4.0

    nx = -dx * normal_strength
    ny = dy * normal_strength   # Стандарт OpenGL (+Y вверх) для Blender 4.3 и glTF 2.0
    nz = np.ones_like(h)
    inv_len = 1.0 / (np.sqrt(nx * nx + ny * ny + nz * nz) + 1e-8)
    normal_rgb = np.stack([
        (nx * inv_len * 0.5 + 0.5) * 255.0,
        (ny * inv_len * 0.5 + 0.5) * 255.0,
        (nz * inv_len * 0.5 + 0.5) * 255.0,
    ], axis=-1).clip(0, 255).astype(np.uint8)

    local_mean = cv2.GaussianBlur(h, (0, 0), sigmaX=9.0)
    cavity = np.clip(local_mean - h, -0.5, 0.5)
    rough = np.clip(base_roughness + cavity * roughness_contrast * 2.0, 0.08, 0.98)
    rough_u8 = apply_uv_bleed((rough * 255.0).astype(np.uint8), uv_mask, erode_px=0, bleed_px=16)
    gloss_u8 = 255 - rough_u8
    return normal_rgb, rough_u8, gloss_u8
