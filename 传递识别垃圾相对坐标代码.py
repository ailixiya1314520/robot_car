import zmq

import cv2
import numpy as np
import torch
import base64
import json
from models.experimental import attempt_load
from utils.augmentations import letterbox
from utils.general import non_max_suppression, scale_boxes
from utils.torch_utils import select_device

import pathlib
temp = pathlib.PosixPath
pathlib.PosixPath = pathlib.WindowsPath

"""实例化用来接收帧的zmq对象"""
context = zmq.Context()
"""zmq对象建立TCP链接"""
footage_socket = context.socket(zmq.PAIR)
footage_socket.bind('tcp://*:5555')

"""实例化用来发送坐标的zmq对象"""
coord_context = zmq.Context()
coord_socket = coord_context.socket(zmq.PAIR)
coord_socket.bind('tcp://*:5556')

# 初始化设备
device = select_device('')  # 默认使用CUDA如果可用，否则使用CPU
half = device.type != 'cpu'  # 使用半精度(FP16)如果支持

# 加载模型
model = attempt_load('best.pt', device=device)  # 使用yolov5s预训练模型
if half:
    model.half()  # 转换为FP16

# 获取类别名称
names = model.module.names if hasattr(model, 'module') else model.names

# # 初始化摄像头
# cap = cv2.VideoCapture(0)  # 0表示默认摄像头，可替换为视频路径
# cap.set(cv2.CAP_PROP_FRAME_WIDTH, 1280)
# cap.set(cv2.CAP_PROP_FRAME_HEIGHT, 720)

# 推理参数设置
conf_thres = 0.25  # 置信度阈值
iou_thres = 0.45  # IOU阈值

# FPS计算
prev_time = 0


def plot_boxes(frame, det, names):
    h, w = frame.shape[:2]
    coordinates = []
    
    for *xyxy, conf, cls in reversed(det):
        x1, y1, x2, y2 = map(int, xyxy)
        # 坐标边界保护
        x1, y1 = max(0, x1), max(0, y1)
        x2, y2 = min(w - 1, x2), min(h - 1, y2)

        # 将坐标添加到列表中（仅包含坐标信息，移除类别和置信度）
        coordinates.append({
            "x1": x1,
            "y1": y1,
            "x2": x2,
            "y2": y2
        })
        
        '''通过串口传输（x1,y2)和(x2,y2)，这两个坐标对应的是下面的俩个点的坐标'''
        print(f"坐标：({x1}, {y2}), ({x2}, {y2})")

        # 绘制矩形框
        cv2.rectangle(frame, (x1, y1), (x2, y2), (0, 255, 0), 2)

        # 文本位置自适应
        text_y = y1 - 10 if y1 > 20 else y1 + 20
        cv2.putText(frame,
                    f"{names[int(cls)]} {conf:.2f}",
                    (x1, text_y),
                    cv2.FONT_HERSHEY_SIMPLEX,
                    0.5, (0, 255, 0), 2)
    
    # 发送坐标信息到树莓派
    if coordinates:
        coord_socket.send_string(json.dumps(coordinates))
        
    return frame


while True:

    print("listening...")
    # 接收 ZMQ 数据并解码
    frame_data = footage_socket.recv_string()
    img_data = base64.b64decode(frame_data)
    npimg = np.frombuffer(img_data, dtype=np.uint8)
    source = cv2.imdecode(npimg, cv2.IMREAD_COLOR)

    if source is None:
        print("Frame decoding failed!")
        continue

    # 保留、复制 `source`
    frame = source.copy()

    # 图像预处理 - 减小处理尺寸以提高速度
    img = letterbox(frame, new_shape=320)[0]  # 降低处理尺寸从640到320
    img = img[:, :, ::-1].copy()  # BGR -> RGB
    img = img.transpose(2, 0, 1)  # HWC -> CHW
    img = np.ascontiguousarray(img)

    img = torch.from_numpy(img).to(device)
    img = img.half() if half else img.float()
    img = img / 255.0  # 归一化
    if img.ndimension() == 3:
        img = img.unsqueeze(0)

    # 推理（Inference）
    with torch.no_grad():
        pred = model(img)[0]

    # NMS
    pred = non_max_suppression(pred, conf_thres, iou_thres)

    # 绘制检测框
    det = pred[0]
    if len(det):
        det[:, :4] = scale_boxes(img.shape[2:], det[:, :4], frame.shape[:2]).round()
        frame = plot_boxes(frame, det, names)

    # 显示结果
    cv2.imshow('YOLOv5 Detection', frame)

    # 按 'q' 键退出
    if cv2.waitKey(1) == ord('q'):
        break

cv2.destroyAllWindows()
coord_socket.close()
footage_socket.close()
