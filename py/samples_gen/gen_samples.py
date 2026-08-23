"""
样本图片生成脚本
使用 numpy 和 OpenCV 生成 OK/NG 样本图片，
供视觉检测规则标定与验证使用。

运行环境：Python 3.x + OpenCV + numpy
安装依赖：pip install opencv-python numpy

用法：
    python3 gen_samples.py            # 生成 OK 和 NG 样本图片到 samples/ 目录

作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
闲鱼号：tb43915564
修改日期：2026/7/4
项目已申请版权，请勿倒卖！
"""

import numpy as np
import cv2

# OK图：ROI(20,20,80,60)区域有亮色标签
ok_img = np.full((120, 160), 20, dtype=np.uint8)
ok_img[20:80, 20:100] = 220
cv2.imwrite('samples/ok/001.png', ok_img)

# NG图：全暗，无标签
ng_img = np.full((120, 160), 20, dtype=np.uint8)
cv2.imwrite('samples/ng/001.png', ng_img)

print('样本图生成完毕')
