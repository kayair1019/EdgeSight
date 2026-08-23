"""
ROI 坐标与灰度阈值自动估算脚本
通过分析真实样本图片（OK/NG），自动估算 ROI 框坐标和 mean_gray 阈值，
并将结果写回 demo_recipe.json。

运行环境：Python 3.x + OpenCV + numpy
安装依赖：pip install opencv-python numpy

用法：
    python3 calibrate.py              # 分析并输出建议值
    python3 calibrate.py --apply      # 分析并直接更新 demo_recipe.json
    python3 calibrate.py --visualize  # 同时在每张图上绘制 ROI 并保存到 calibrate_output/

作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
闲鱼号：tb43915564
修改日期：2026/6/22
项目已申请版权，请勿倒卖！
"""

import os
import sys
import json
import glob
import argparse
from collections import namedtuple
import numpy as np
import cv2

USE_SAMPLES = False 

# ────────────────────────── 常量配置 ──────────────────────────
if  USE_SAMPLES:
    OK_DIR  = "../../samples/ok"
    NG_DIR  = "../../samples/ng"
else:
    OK_DIR  = "../../samples_bak/ok"
    NG_DIR  = "../../samples_bak/ng"

RECIPE_PATH = "../../demo_recipe.json"
OUTPUT_DIR  = "calibrate_output"
REFERENCE_OK_IMAGE_NAME = "004.jpg"  # 基准ok图

# HSV 黄色检测范围（OpenCV H: 0~179, S/V: 0~255）
# H代表色相，S代表饱和度，V代表亮度，色相代表颜色，饱和度代表如果褪色、变淡就会下降
YELLOW_H_LOW,  YELLOW_H_HIGH  = 18, 38
YELLOW_S_LOW,  YELLOW_S_HIGH  = 30, 255
YELLOW_V_LOW,  YELLOW_V_HIGH  = 100, 255

# 基准图 ROI 内缩像素数（作用于 004.jpg 的标签 bbox）
ROI_SHRINK_PX = 0

# 阈值安全裕量比例（在 OK 最小值与 NG 最大值之间留多少余量）
THRESHOLD_MARGIN_RATIO = 0.3

# ── 动态阈值标定安全系数（与 THRESHOLD_MARGIN_RATIO 并列）──
POSITION_SAFETY = 1.2   # 偏移类：取最大值 × 1.2，包容正常波动
TEMPLATE_SAFETY = 0.95  # 相似度类：取最小值 × 0.95，确保所有 OK 样本通过
COLOR_SAFETY    = 0.8   # 像素数类：取最小值 × 0.8
EDGE_SAFETY     = 0.8   # 面积类：取最小值 × 0.8


# ────────────────────────── 工具函数 ──────────────────────────

def load_images(directory: str):
    """
    加载指定目录下的所有 jpg/png 图片。
    返回 (路径列表, BGR图像列表)。
    """
    exts = ("*.jpg", "*.jpeg", "*.png", "*.bmp")
    paths = []
    for ext in exts:
        paths.extend(sorted(glob.glob(os.path.join(directory, ext))))

    images = []
    for p in paths:
        img = cv2.imread(p)
        if img is None:
            print(f"  [WARN] 无法读取图片：{p}，已跳过")
            continue
        images.append((p, img))
    return images


def extract_contours(find_contours_result):
    """
    兼容 OpenCV 3/4 的 findContours 返回值。
    返回 (contours, hierarchy)。
    """
    if len(find_contours_result) == 2:
        contours, hierarchy = find_contours_result
        return contours, hierarchy

    if len(find_contours_result) == 3:
        _, contours, hierarchy = find_contours_result
        return contours, hierarchy

    raise ValueError("cv2.findContours 返回值格式不受支持")


def detect_yellow_bbox(bgr_img: np.ndarray):
    """
    在 HSV 色彩空间中检测黄色区域，返回其最小外接矩形 (x, y, w, h)。
    若未找到黄色区域，返回 None。
    """
    hsv = cv2.cvtColor(bgr_img, cv2.COLOR_BGR2HSV)
    lower = np.array([YELLOW_H_LOW,  YELLOW_S_LOW,  YELLOW_V_LOW])
    upper = np.array([YELLOW_H_HIGH, YELLOW_S_HIGH, YELLOW_V_HIGH])
    # cv2.inRange 会返回一个二值掩码，满足条件的像素值为 255，不满足的为 0
    mask  = cv2.inRange(hsv, lower, upper)

    # 形态学闭运算，填充标签内部小孔洞
    kernel = cv2.getStructuringElement(cv2.MORPH_RECT, (15, 15))
    mask   = cv2.morphologyEx(mask, cv2.MORPH_CLOSE, kernel)

    # 找轮廓，取面积最大的作为标签区域
    contours_result = cv2.findContours(mask, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_SIMPLE)
    contours, _ = extract_contours(contours_result)
    if not contours:
        return None

    largest = max(contours, key=cv2.contourArea)
    if cv2.contourArea(largest) < 500:
        return None

    x, y, w, h = cv2.boundingRect(largest)
    return (x, y, w, h)


def shrink_roi(bbox, shrink_px: int, img_shape):
    """
    将 bbox (x, y, w, h) 向内缩 shrink_px 像素，
    并确保不超出图像边界。
    返回缩小后的 (x, y, w, h)。
    """
    img_h, img_w = img_shape[:2]
    x, y, w, h = bbox

    x_new = min(x + shrink_px, img_w - 1)
    y_new = min(y + shrink_px, img_h - 1)
    w_new = max(w - 2 * shrink_px, 1)
    h_new = max(h - 2 * shrink_px, 1)

    # 越界裁剪
    if x_new + w_new > img_w:
        w_new = img_w - x_new
    if y_new + h_new > img_h:
        h_new = img_h - y_new

    return (x_new, y_new, w_new, h_new)




def resolve_final_roi(ok_bboxes: list,
                      reference_image_name: str = REFERENCE_OK_IMAGE_NAME,
                      shrink_px: int = ROI_SHRINK_PX):
    """
    根据指定基准 OK 图片返回最终固定检测窗口。
    当前策略先取基准图对应的完整标签 bbox，
    再按 shrink_px 执行一次内缩。
    """
    if not ok_bboxes:
        raise ValueError("没有可用的 OK 样本 ROI")

    return find_reference_roi(ok_bboxes, reference_image_name, shrink_px)


def find_reference_roi(ok_bboxes: list, reference_image_name: str, shrink_px: int):
    """
    从 OK 样本 bbox 列表中查找指定基准图片的标签 bbox。
    找到后按 shrink_px 做一次内缩，并返回最终 ROI。
    """
    normalized_reference = reference_image_name.lower()
    for path, img, bbox in ok_bboxes:
        '''遍历路径列表，找到与基准图文件名匹配的项（忽略大小写），并返回对应的 bbox'''
        if os.path.basename(path).lower() == normalized_reference:
            return shrink_roi(bbox, shrink_px, img.shape)

    raise ValueError(f"未找到基准 OK 图片：{reference_image_name}")


def mean_gray_in_roi(bgr_img: np.ndarray, roi):
    """
    在 bgr_img 的 roi (x, y, w, h) 区域内计算灰度均值。
    """
    x, y, w, h = roi
    gray = cv2.cvtColor(bgr_img, cv2.COLOR_BGR2GRAY)
    patch = gray[y:y + h, x:x + w]
    if patch.size == 0:
        raise ValueError("ROI 超出图像边界或为空")

    # 计算均值前先检查是否存在非有限值，避免后续产生 NaN 阈值
    mean_value = float(np.mean(patch))
    if not np.isfinite(mean_value):
        raise ValueError("ROI 灰度均值无效")

    return mean_value


def suggest_threshold(ok_means: list, ng_means: list):
    """
    根据 OK/NG 灰度均值列表，建议一个分隔阈值。
    策略：在 (ok_min - ng_max) 区间内取加权中点，偏向 OK 侧留余量。
    返回 (阈值, 是否可分离)。
    """
    ok_min = min(ok_means)
    ng_max = max(ng_means)

    if not np.isfinite(ok_min) or not np.isfinite(ng_max):
        raise ValueError("OK/NG 样本灰度均值存在无效值，无法建议阈值")

    if ok_min <= ng_max:
        # OK 与 NG 存在重叠，无法线性分离
        midpoint = (ok_min + ng_max) / 2.0
        return midpoint, False

    gap = ok_min - ng_max
    threshold = ng_max + gap * (1.0 - THRESHOLD_MARGIN_RATIO)
    return threshold, True


def validate_apply_allowed(apply: bool, separable: bool, has_ng_samples: bool):
    """
    校验当前调参结果是否允许写回配方文件。
    当缺少 NG 样本或 OK/NG 仍然重叠时，禁止使用 --apply 落盘。
    """
    if not apply:
        return

    if not has_ng_samples:
        raise ValueError("缺少 NG 样本，禁止写入 demo_recipe.json，请补充负样本后重新调参")

    if not separable:
        raise ValueError("当前 OK/NG 灰度分布仍有重叠，禁止写入 demo_recipe.json，请先调整 ROI 或补充样本")


def collect_mean_values(samples: list, roi, sample_type: str):
    """
    计算一组样本在指定 ROI 下的灰度均值。
    若 ROI 对任一样本无效，则直接报错，避免后续产生 NaN 阈值。
    """
    means = []
    for path, img in samples:
        try:
            mean_value = mean_gray_in_roi(img, roi)
        except ValueError as exc:
            file_name = os.path.basename(path)
            raise ValueError(f"{sample_type} 样本 {file_name}: {exc}") from exc

        means.append(mean_value)
        print(f"  {os.path.basename(path)}: mean_gray = {mean_value:.1f}")

    return means


def draw_roi_on_image(bgr_img: np.ndarray, roi, label: str, color=(0, 255, 0)):
    """
    在图像上绘制 ROI 矩形和标签文字。
    返回绘制后的图像副本（不修改原图）。
    """
    vis = bgr_img.copy()
    x, y, w, h = roi
    cv2.rectangle(vis, (x, y), (x + w, y + h), color, 3)
    cv2.putText(vis, label, (x, max(y - 10, 20)),
                cv2.FONT_HERSHEY_SIMPLEX, 0.8, color, 2, cv2.LINE_AA)
    return vis


def extract_template_image(ok_img: np.ndarray, roi, output_path: str):
    """
    从基准 OK 图的 ROI 区域裁剪灰度模板，保存为 PNG。
    供 template_match 规则使用。
    不返回任何值（仅产生文件副作用）。
    """
    x, y, w, h = roi
    gray = cv2.cvtColor(ok_img, cv2.COLOR_BGR2GRAY)
    template = gray[y:y + h, x:x + w]
    os.makedirs(os.path.dirname(output_path), exist_ok=True)
    cv2.imwrite(output_path, template)
    print(f"  [TEMPLATE] 模板图片已保存至 {output_path}")


def suggest_canny_params(roi_gray: np.ndarray):
    """
    对 ROI 灰度图用 Otsu 自动建议 Canny 高低阈值。
    返回 (low, high)。
    """
    _, binary = cv2.threshold(roi_gray, 0, 255, cv2.THRESH_BINARY + cv2.THRESH_OTSU)
    high = int(binary.mean() * 2)
    high = max(high, 50)
    low = high // 2
    return low, high


def calculate_label_centroid(ok_img: np.ndarray, roi):
    """
    在 ROI 区域内用 Otsu 二值化 + moments 计算标签重心。
    返回 (cx, cy)，单位为像素，相对于 ROI 坐标系。
    """
    x, y, w, h = roi
    gray = cv2.cvtColor(ok_img, cv2.COLOR_BGR2GRAY)
    patch = gray[y:y + h, x:x + w]
    _, binary = cv2.threshold(patch, 0, 255, cv2.THRESH_BINARY + cv2.THRESH_OTSU)
    m = cv2.moments(binary)
    if abs(m['m00']) < 1e-6:
        return float(w / 2), float(h / 2)
    cx = m['m10'] / m['m00']
    cy = m['m01'] / m['m00']
    return cx, cy


def collect_position_offsets(ok_samples, roi, ref_img):
    """
    以 ref_img 为基准，计算每张 OK 图（不含基准图自身）的重心偏移距离。
    返回偏移列表。
    """
    ref_cx, ref_cy = calculate_label_centroid(ref_img, roi)

    offsets = []
    # 遍历ok图
    for path, img in ok_samples:
        # 跳过基准图自身，避免 offset=0 污染统计（虽不影响 max，但语义更清晰）
        if os.path.basename(path).lower() == REFERENCE_OK_IMAGE_NAME.lower():
            continue
        try:
            cx, cy = calculate_label_centroid(img, roi)
            offset = np.sqrt((cx - ref_cx) ** 2 + (cy - ref_cy) ** 2)
            offsets.append(offset)
            print(f"  {os.path.basename(path)}: offset = {offset:.2f}")
        except Exception as exc:
            file_name = os.path.basename(path)
            print(f"  [WARN] OK 样本 {file_name}: 位置偏移计算失败 ({exc})，已跳过")
    return offsets


def collect_template_scores(ok_samples, roi, ref_img):
    """
    以 ref_img ROI 为模板，对每张 OK 图（不含基准图自身）执行模板匹配。
    返回相似度列表。
    """
    ref_gray = cv2.cvtColor(ref_img, cv2.COLOR_BGR2GRAY)
    x, y, w, h = roi
    templ = ref_gray[y:y + h, x:x + w]

    scores = []
    for path, img in ok_samples:
        # 跳过基准图自身，避免 score≈1.0 污染统计（虽不影响 min，但语义更清晰）
        if os.path.basename(path).lower() == REFERENCE_OK_IMAGE_NAME.lower():
            continue
        try:
            gray = cv2.cvtColor(img, cv2.COLOR_BGR2GRAY)
            patch = gray[y:y + h, x:x + w]
            max_val = _calc_template_score(patch, templ)
            scores.append(max_val)
            print(f"  {os.path.basename(path)}: similarity = {max_val:.4f}")
        except Exception as exc:
            file_name = os.path.basename(path)
            print(f"  [WARN] OK 样本 {file_name}: 模板匹配计算失败 ({exc})，已跳过")
    return scores


def collect_color_pixel_counts(ok_samples, roi):
    """
    对每张 OK 图在 ROI 内统计黄色像素数（复用已有 HSV 常量），返回像素数列表。
    """
    counts = []
    for path, img in ok_samples:
        try:
            x, y, w, h = roi
            patch = img[y:y + h, x:x + w]
            count = _calc_color_pixels(patch)
            counts.append(count)
            print(f"  {os.path.basename(path)}: pixel_count = {count}")
        except Exception as exc:
            file_name = os.path.basename(path)
            print(f"  [WARN] OK 样本 {file_name}: 颜色像素统计失败 ({exc})，已跳过")
    return counts


def collect_edge_contour_areas(ok_samples, roi, canny_low, canny_high):
    """
    对每张 OK 图在 ROI 内执行 Canny + findContours，返回最大轮廓面积列表。
    """
    areas = []
    for path, img in ok_samples:
        try:
            x, y, w, h = roi
            gray = cv2.cvtColor(img, cv2.COLOR_BGR2GRAY)
            patch = gray[y:y + h, x:x + w]
            max_area = _calc_edge_area(patch, canny_low, canny_high)
            areas.append(max_area)
            print(f"  {os.path.basename(path)}: max_area = {max_area:.1f}")
        except Exception as exc:
            file_name = os.path.basename(path)
            print(f"  [WARN] OK 样本 {file_name}: 边缘轮廓计算失败 ({exc})，已跳过")
    return areas


def validate_multi_rule_separation(rule_name, ok_values, ng_values,
                                    threshold, higher_is_pass):
    """
    验证 OK/NG 样本在当前阈值下是否可分离。
    higher_is_pass=True 表示值越大越倾向 OK（template_match/color_area/edge_contour）。
    higher_is_pass=False 表示值越小越倾向 OK（position_offset）。
    返回 True 表示分离性可接受，False 表示存在重叠风险。
    """
    if not ok_values:
        print(f"  [ERROR] {rule_name}: 无有效 OK 样本数据，无法验证")
        return False

    if not ng_values:
        print(f"  [WARN] {rule_name}: 无 NG 样本，跳过分离性验证")
        return True  # 无 NG 时不阻止，仅警告

    if higher_is_pass:
        # 正常品值应大，异常品值应小
        ng_max = max(ng_values)
        if threshold <= ng_max:
            print(f"  [WARN] {rule_name}: 阈值 {threshold:.2f} <= NG 最大值 {ng_max:.2f}，"
                  f"OK/NG 存在重叠，建议补充样本或调整安全系数")
            return False
        print(f"  [PASS] {rule_name}: 阈值 {threshold:.2f} > NG 最大值 {ng_max:.2f}，可分离")
    else:
        # 正常品偏移应小，异常品偏移应大
        ng_min = min(ng_values)
        if threshold >= ng_min:
            print(f"  [WARN] {rule_name}: 阈值 {threshold:.2f} >= NG 最小值 {ng_min:.2f}，"
                  f"OK/NG 存在重叠，建议补充样本或调整安全系数")
            return False
        print(f"  [PASS] {rule_name}: 阈值 {threshold:.2f} < NG 最小值 {ng_min:.2f}，可分离")

    return True


def update_recipe(recipe_path: str, roi,
                  gray_threshold: float,
                  template_threshold: float,
                  color_threshold: float,
                  edge_threshold: float,
                  position_threshold: float,
                  template_path: str = None,
                  hsv_lower: str = None, hsv_upper: str = None,
                  canny_low: int = None, canny_high: int = None,
                  expected_cx: float = None, expected_cy: float = None):
    """
    读取 recipe_path 中的 JSON，全量替换所有 5 个 checkpoint。
    所有阈值均从 OK 样本集动态计算，不硬编码。
    注意：此函数会完全覆盖 checkpoints 数组，用户手动添加的自定义检测点将丢失。
    """
    with open(recipe_path, "r", encoding="utf-8") as f:
        recipe = json.load(f)

    x, y, w, h = roi
    roi_dict = {"x": int(x), "y": int(y), "width": int(w), "height": int(h)}

    recipe["recipeVersion"] = "v2.0"
    recipe["checkpoints"] = [
        {
            "name": "label_gray",
            "ruleType": "mean_gray",
            "roi": roi_dict,
            "threshold": round(gray_threshold, 1)
        },
        {
            "name": "label_template",
            "ruleType": "template_match",
            "roi": roi_dict,
            "threshold": round(template_threshold, 4),
            "params": {"template_path": template_path}
        },
        {
            "name": "label_color",
            "ruleType": "color_area",
            "roi": roi_dict,
            "threshold": round(color_threshold, 1),
            "params": {
                "hsv_lower": hsv_lower or f"{YELLOW_H_LOW},{YELLOW_S_LOW},{YELLOW_V_LOW}",
                "hsv_upper": hsv_upper or f"{YELLOW_H_HIGH},{YELLOW_S_HIGH},{YELLOW_V_HIGH}"
            }
        },
        {
            "name": "label_edge",
            "ruleType": "edge_contour",
            "roi": roi_dict,
            "threshold": round(edge_threshold, 1),
            "params": {
                "canny_low": str(canny_low) if canny_low is not None else "50",
                "canny_high": str(canny_high) if canny_high is not None else "150"
            }
        },
        {
            "name": "label_position",
            "ruleType": "position_offset",
            "roi": roi_dict,
            "threshold": round(position_threshold, 2),
            "params": {
                "expected_cx": str(round(expected_cx, 1)) if expected_cx is not None else "0.0",
                "expected_cy": str(round(expected_cy, 1)) if expected_cy is not None else "0.0"
            }
        }
    ]

    with open(recipe_path, "w", encoding="utf-8") as f:
        json.dump(recipe, f, indent=4, ensure_ascii=False)

    print(f"[OK] 已更新 {recipe_path}（5 个检测点）")
    return True


# 多算法标定结果命名元组，创建一个带名字的元组类，类名为MultiAlgoResult,
# 类里边包含字段如template_threshold...等，类似于C语言结构体，namedtuple就类似struct
MultiAlgoResult = namedtuple('MultiAlgoResult', [
    'template_threshold', 'color_threshold', 'edge_threshold', 'position_threshold',
    'template_path', 'canny_low', 'canny_high', 'cx', 'cy', 'ref_img'
])


# ── 单图纯计算函数（供 collect_* 和 _compute_image_metrics 共用，无副作用）──

def _calc_color_pixels(roi_bgr: np.ndarray):
    """计算 ROI 区域内黄色像素数（纯计算，不打印）"""
    lower = np.array([YELLOW_H_LOW, YELLOW_S_LOW, YELLOW_V_LOW])
    upper = np.array([YELLOW_H_HIGH, YELLOW_S_HIGH, YELLOW_V_HIGH])
    hsv = cv2.cvtColor(roi_bgr, cv2.COLOR_BGR2HSV)
    mask = cv2.inRange(hsv, lower, upper)
    return cv2.countNonZero(mask)


def _calc_edge_area(roi_gray: np.ndarray, canny_low: int, canny_high: int):
    """计算 ROI 灰度图的最大轮廓面积（纯计算，不打印）"""
    edges = cv2.Canny(roi_gray, canny_low, canny_high)
    return cv2.countNonZero(edges)
    '''
    # 注释掉，仅用边缘像素点做判断
    cnt_rs = cv2.findContours(edges, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_SIMPLE)
    cnts, _ = extract_contours(cnt_rs)
    return max((cv2.contourArea(c) for c in cnts), default=0.0)
    '''

def _calc_template_score(roi_gray: np.ndarray, templ: np.ndarray):
    """计算 ROI 灰度图与模板的匹配相似度（纯计算，不打印）"""
    result = cv2.matchTemplate(roi_gray, templ, cv2.TM_CCOEFF_NORMED)
    _, max_val, _, _ = cv2.minMaxLoc(result)
    return max_val


def _compute_image_metrics(img: np.ndarray, final_roi: tuple, ref_img, canny_low: int, canny_high: int, cent_x: float, cent_y: float):
    """
    计算单张图像的各算法指标值。
    返回 (tmpl_score, color_pixels, edge_area, offset)
    """
    x, y, w, h = final_roi
    gray = cv2.cvtColor(img, cv2.COLOR_BGR2GRAY)
    patch = gray[y:y+h, x:x+w]

    # 模板匹配分数
    if ref_img is not None:
        ref_gray = cv2.cvtColor(ref_img, cv2.COLOR_BGR2GRAY)
        templ = ref_gray[y:y+h, x:x+w]
        tmpl = _calc_template_score(patch, templ)
    else:
        tmpl = 0

    # 颜色像素数
    clr = _calc_color_pixels(img[y:y+h, x:x+w])

    # 边缘轮廓面积
    e_area = _calc_edge_area(patch, canny_low, canny_high)

    # 位置偏移
    cx_i, cy_i = calculate_label_centroid(img, final_roi)
    offset = np.sqrt((cx_i - cent_x)**2 + (cy_i - cent_y)**2)

    return tmpl, clr, e_area, offset


def calibrate_multi_algorithms(ok_samples, ng_samples, final_roi, verbose=True):
    """
    计算4种检测算法的动态阈值，并执行OK/NG分离性验证。
    verbose=True 时打印详细计算过程和分离性验证结果。
    返回 (template_threshold, color_threshold, edge_threshold, position_threshold,
           template_path, canny_low, canny_high, cx, cy, ref_img)
    """
    # 查找基准图
    ref_img = None
    for path, img in ok_samples:
        if os.path.basename(path).lower() == REFERENCE_OK_IMAGE_NAME.lower():
            ref_img = img
            break

    if ref_img is None:
        if verbose:
            print("  [WARN] 未找到基准图，使用默认阈值")
        return
        

    template_path = os.path.join("templates", "label_std.png")
    extract_template_image(ref_img, final_roi, template_path)

    # Canny 参数建议
    ref_gray = cv2.cvtColor(ref_img, cv2.COLOR_BGR2GRAY)
    rx, ry, rw, rh = final_roi
    roi_patch = ref_gray[ry:ry+rh, rx:rx+rw]
    canny_low, canny_high = suggest_canny_params(roi_patch)

    # 期望重心
    cx, cy = calculate_label_centroid(ref_img, final_roi)

    if verbose:
        print(f"  Canny: low={canny_low}, high={canny_high}")
        print(f"  Centroid: cx={cx:.1f}, cy={cy:.1f}")
        print("计算动态阈值...")

    # 位置偏移
    offsets = collect_position_offsets(ok_samples, final_roi, ref_img)
    position_threshold = max(offsets) * POSITION_SAFETY

    # 模板匹配
    scores = collect_template_scores(ok_samples, final_roi, ref_img)
    template_threshold = min(scores) * TEMPLATE_SAFETY

    # 颜色面积
    pixel_counts = collect_color_pixel_counts(ok_samples, final_roi)
    color_threshold = min(pixel_counts) * COLOR_SAFETY

    # 边缘轮廓
    edge_areas = collect_edge_contour_areas(ok_samples, final_roi, canny_low, canny_high)
    edge_threshold = min(edge_areas) * EDGE_SAFETY

    if verbose:
        print(f"  position_offset threshold: {position_threshold:.2f}")
        print(f"  template_match threshold: {template_threshold:.4f}")
        print(f"  color_area threshold: {color_threshold:.1f}")
        print(f"  edge_contour threshold: {edge_threshold:.1f}")
        print("验证 OK/NG 分离性...")
        if ng_samples:
            ng_offsets = collect_position_offsets(ng_samples, final_roi, ref_img)
            validate_multi_rule_separation("position_offset", offsets, ng_offsets,
                                           position_threshold, higher_is_pass=False)
            ng_scores = collect_template_scores(ng_samples, final_roi, ref_img)
            validate_multi_rule_separation("template_match", scores, ng_scores,
                                           template_threshold, higher_is_pass=True)
            ng_pixel_counts = collect_color_pixel_counts(ng_samples, final_roi)
            validate_multi_rule_separation("color_area", pixel_counts, ng_pixel_counts,
                                           color_threshold, higher_is_pass=True)
            ng_edge_areas = collect_edge_contour_areas(ng_samples, final_roi,
                                                        canny_low, canny_high)
            validate_multi_rule_separation("edge_contour", edge_areas, ng_edge_areas,
                                           edge_threshold, higher_is_pass=True)
        else:
            print("  [WARN] 无 NG 样本，跳过分离性验证")

    #表示给类里边的字段赋值
    return MultiAlgoResult(template_threshold, color_threshold, edge_threshold, position_threshold,
                          template_path, canny_low, canny_high, cx, cy, ref_img)


# ────────────────────────── 主流程 ──────────────────────────

def main():
    # 0. 解析命令行参数 ──────────────────────────────────────
    parser = argparse.ArgumentParser(
        description="ROI & threshold calibration script"
    )
    parser.add_argument(
        "--apply", action="store_true",
        help="将估算结果直接写入 demo_recipe.json"
    )
    parser.add_argument(
        "--visualize", action="store_true",
        help="保存带 ROI 标注的可视化图片到 calibrate_output/"
    )
    args = parser.parse_args()

    # ── 1. 加载样本图片 ──────────────────────────────────────
    print("=" * 60)
    print("加载 OK 样本...")
    ok_samples = load_images(OK_DIR)
    print(f"  找到 {len(ok_samples)} 张 OK 图")

    print("加载 NG 样本...")
    ng_samples = load_images(NG_DIR)
    print(f"  找到 {len(ng_samples)} 张 NG 图")

    if not ok_samples:
        print("[ERROR] OK 样本为空，退出")
        sys.exit(1)

    # ── 2. 对每张 OK 图检测黄色区域，收集 bbox，bbox代表边界框 ────────────────
    print("=" * 60)
    print("分析 OK 样本中的黄色标签位置...")
    ok_bboxes = []
    for path, img in ok_samples:
        bbox = detect_yellow_bbox(img)
        if bbox is None:
            print(f"  [WARN] {os.path.basename(path)}: 未检测到黄色区域，已跳过")
            continue
        print(f"  {os.path.basename(path)}: 原始 bbox = {bbox}")
        ok_bboxes.append((path, img, bbox))

    if not ok_bboxes:
        print("[ERROR] 所有 OK 样本均未检测到黄色区域，请检查 HSV 阈值")
        sys.exit(1)

    # ── 3. 使用指定基准图的完整标签 bbox 作为固定单 ROI ────────
    try:
        final_roi = resolve_final_roi(ok_bboxes, REFERENCE_OK_IMAGE_NAME, ROI_SHRINK_PX)
    except ValueError as exc:
        print(f"[ERROR] {exc}")
        sys.exit(1)

    print(f"\n推荐 ROI（基准图 {REFERENCE_OK_IMAGE_NAME} 完整标签，内缩 {ROI_SHRINK_PX}px）：x={final_roi[0]}, y={final_roi[1]}, "
          f"w={final_roi[2]}, h={final_roi[3]}")

    # ── 4. 用最终 ROI 计算所有图的灰度均值 ────────────────────
    print("=" * 60)
    print("计算各样本在 ROI 内的灰度均值...")

    try:
        print("\n  [OK 样本]")
        ok_means = collect_mean_values(ok_samples, final_roi, "OK")

        print("\n  [NG 样本]")
        ng_means = collect_mean_values(ng_samples, final_roi, "NG")
    except ValueError as exc:
        print(f"[ERROR] {exc}")
        sys.exit(1)

    # ── 5. 统计信息 ────────────────────────────────────────────
    print("=" * 60)
    print("统计摘要：")
    print(f"  OK  mean_gray: min={min(ok_means):.1f}, "
          f"max={max(ok_means):.1f}, avg={np.mean(ok_means):.1f}")
    if ng_means:
        print(f"  NG  mean_gray: min={min(ng_means):.1f}, "
              f"max={max(ng_means):.1f}, avg={np.mean(ng_means):.1f}")

    # ── 6. 建议阈值 ────────────────────────────────────────────
    print("=" * 60)
    separable = True
    if ng_means:
        threshold, separable = suggest_threshold(ok_means, ng_means)
        if separable:
            print(f"OK 与 NG 可线性分离，建议阈值 = {threshold:.1f}")
            print(f"  (OK 最小值 {min(ok_means):.1f}  >  阈值  >  NG 最大值 {max(ng_means):.1f})")
        else:
            print(f"[WARN] OK 与 NG 存在重叠！建议阈值 = {threshold:.1f}（请手动核查）")
            print(f"  OK min = {min(ok_means):.1f}, NG max = {max(ng_means):.1f}")
    else:
        print("[WARN] 无 NG 样本，阈值取 OK 均值的 70%")
        threshold = np.mean(ok_means) * 0.70

    print(f"\n最终建议：")
    print(f"  ROI       : x={final_roi[0]}, y={final_roi[1]}, "
          f"w={final_roi[2]}, h={final_roi[3]}")
    print(f"  threshold : {threshold:.1f}")


    # ── 多算法标定计算（展示给用户验证）──
    print("=" * 60)
    print("标定多算法参数...")
    result = calibrate_multi_algorithms(ok_samples, ng_samples, final_roi, verbose=True)

    # ── 7. 可视化输出 ──────────────────────────────────────────
    if args.visualize:

        # ── 画框 + 多算法指标标注 ──
        os.makedirs(OUTPUT_DIR, exist_ok=True)
        all_samples = [("ok", ok_samples), ("ng", ng_samples)]
        for tag, samples in all_samples:
            for path, img in samples:
                mean = mean_gray_in_roi(img, final_roi)
                verdict = "OK" if mean >= threshold else "NG"
                color  = (0, 200, 0) if verdict == "OK" else (0, 0, 220)

                # 计算各算法单图指标
                tmpl, clr, e_area, off = _compute_image_metrics(
                    img, final_roi, result.ref_img, result.canny_low, result.canny_high,
                    result.cx, result.cy)

                label = (f"m={mean:.0f}t={tmpl:.2f}c={clr}e={e_area:.0f}o={off:.1f}")
                vis    = draw_roi_on_image(img, final_roi, label, color)
                out_name = f"{tag}_{os.path.basename(path)}"
                out_path = os.path.join(OUTPUT_DIR, out_name)
                cv2.imwrite(out_path, vis)
                print(f"  [VIS] {out_path}")
        print(f"可视化图片已保存至 {OUTPUT_DIR}/")

    # ── 8. 写回 JSON ───────────────────────────────────────────
    if args.apply:
        print("=" * 60)
        try:
            validate_apply_allowed(args.apply, separable, bool(ng_means))
        except ValueError as exc:
            print(f"[ERROR] {exc}")
            sys.exit(1)

        # 静默计算多算法阈值（不打印，仅取值）
        result = calibrate_multi_algorithms(ok_samples, ng_samples, final_roi, verbose=False)

        # 更新配方（5 个检测点，所有阈值均动态计算）
        update_recipe(RECIPE_PATH, final_roi,
                      gray_threshold=threshold,
                      template_threshold=result.template_threshold,
                      color_threshold=result.color_threshold,
                      edge_threshold=result.edge_threshold,
                      position_threshold=result.position_threshold,
                      template_path=result.template_path,
                      canny_low=result.canny_low, canny_high=result.canny_high,
                      expected_cx=result.cx, expected_cy=result.cy)
    else:
        print("=" * 60)
        print("提示：加 --apply 参数可自动将上述值写入 demo_recipe.json")
        print("      加 --visualize 参数可保存带多算法指标标注的可视化图片")


if __name__ == "__main__":
    main()
