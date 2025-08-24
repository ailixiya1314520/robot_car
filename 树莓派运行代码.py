import cv2
import zmq
import base64
import json
import time
import serial
import serial.tools.list_ports
import picamera
from picamera.array import PiRGBArray

# PC服务器的IP地址
SERVER_IP = '172.20.10.3'

# 查找可用的串口设备
def find_arduino_port():
    # 获取所有可用串口
    ports = list(serial.tools.list_ports.comports())
    
    if not ports:
        print("未找到任何串口设备")
        return None
    
    print("找到以下串口设备:")
    for i, port in enumerate(ports):
        print(f"{i+1}: {port.device} - {port.description}")
    
    # 如果只有一个串口，直接返回
    if len(ports) == 1:
        print(f"自动选择唯一的串口: {ports[0].device}")
        return ports[0].device
    
    # 如果有多个串口，查找可能的Arduino设备
    for port in ports:
        # 通常Arduino的描述中包含"Arduino"或"USB"等关键词
        if "arduino" in port.description.lower() or "usb" in port.description.lower():
            print(f"找到可能是Arduino的设备: {port.device}")
            return port.device
    
    # 如果找不到明确的Arduino设备，返回第一个串口
    print(f"无法确定Arduino设备，使用第一个串口: {ports[0].device}")
    return ports[0].device

# 尝试连接Arduino
arduino_serial = None
try:
    arduino_port = find_arduino_port()
    if arduino_port:
        arduino_serial = serial.Serial(
            port=arduino_port,
            baudrate=9600,
            timeout=1
        )
        print(f"成功连接到串口设备: {arduino_port}")
        time.sleep(2)  # 等待串口连接稳定
except Exception as e:
    print(f"连接串口时出错: {e}")
    arduino_serial = None

"""初始化摄像头部分"""
camera = picamera.PiCamera()
camera.resolution = (320, 240)  # 降低分辨率从(640, 480)到(320, 240)
camera.framerate = 10  # 降低帧率从20到10
# 降低图像质量以减少处理负担
camera.image_denoise = False  # 关闭降噪功能
camera.awb_mode = 'auto'  # 自动白平衡
camera.exposure_mode = 'sports'  # 使用运动模式以减少模糊
rawCapture = PiRGBArray(camera, size=(320, 240))  # 更新缓冲区大小

"""实例化用来发送帧的zmq对象"""
contest = zmq.Context()
footage_socket = contest.socket(zmq.PAIR)
footage_socket.connect(f'tcp://{SERVER_IP}:5555')

"""实例化用来接收坐标的zmq对象"""
coord_context = zmq.Context()
coord_socket = coord_context.socket(zmq.PAIR)
coord_socket.connect(f'tcp://{SERVER_IP}:5556')
coord_socket.RCVTIMEO = 1000  # 设置接收超时为1秒

print(f"连接到服务器: {SERVER_IP}")

try:
    # 设置图像接收线程
    for frame in camera.capture_continuous(rawCapture, format='bgr', use_video_port=True):
        # 获取图像帧
        frame_image = frame.array
        
        # 编码并发送图像
        encoded, buffer = cv2.imencode('.jpg', frame_image)
        jpg_as_text = base64.b64encode(buffer)
        footage_socket.send(jpg_as_text)
        rawCapture.truncate(0)  # 清空缓冲区，准备下一帧
        
        # 尝试接收坐标数据（非阻塞模式）
        try:
            coords_json = coord_socket.recv_string()
            coords_data = json.loads(coords_json)
            
            if coords_data and arduino_serial and arduino_serial.is_open:
                # 只处理第一个检测到的物体（如果有多个）
                obj = coords_data[0]
                x1, y1, x2, y2 = obj["x1"], obj["y1"], obj["x2"], obj["y2"]
                
                # 发送数据到Arduino，只含坐标信息
                # 格式: "x1,y2,x2,y2\n"
                arduino_data = f"{x1},{y2},{x2},{y2}\n"
                try:
                    arduino_serial.write(arduino_data.encode())
                    print(f"发送到Arduino: {arduino_data.strip()}")
                    
                    # 读取Arduino的响应（如果有）
                    if arduino_serial.in_waiting > 0:
                        response = arduino_serial.readline().decode().strip()
                        print(f"Arduino回应: {response}")
                except Exception as e:
                    print(f"向Arduino发送数据时出错: {e}")
            elif coords_data:
                # 如果没有连接Arduino，仍然显示坐标信息
                obj = coords_data[0]
                x1, y1, x2, y2 = obj["x1"], obj["y1"], obj["x2"], obj["y2"]
                print(f"检测到物体 (未发送到Arduino): ({x1},{y2}), ({x2},{y2})")
        
        except zmq.Again:
            # 没有收到坐标数据，继续处理下一帧
            continue
        
        # 添加按键检测，按q退出
        if cv2.waitKey(1) & 0xFF == ord('q'):
            break

except KeyboardInterrupt:
    print("程序被用户中断")
except Exception as e:
    print(f"发生错误: {e}")

finally:
    # 关闭资源
    footage_socket.close()
    coord_socket.close()
    if arduino_serial:
        arduino_serial.close()
    cv2.destroyAllWindows()
    print("程序已正常退出")