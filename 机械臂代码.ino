#include <SoftwareSerial.h>
#include <Servo.h>

// 舵机对象
Servo servo01, servo02, servo03, servo04, servo05, servo06;

// 蓝牙串口通信 (RX, TX)
SoftwareSerial Bluetooth(12, 13);
int servo1Pos = 90, servo2Pos = 150, servo3Pos = 160, servo4Pos = 0, servo5Pos = 0, servo6Pos = 0; // 舵机初始位置
int speedDelay = 10; // 控制舵机动作的延迟时间
// 新增变量
unsigned long lastTrigger = 0;
const int DEBOUNCE_TIME = 500;  // 防抖时间500ms

// 储存接收到的数据
int x1 = 0;
int y2 = 0;
int x2 = 0;

// 缓冲区用于存储接收到的字符串
const int BUFFER_SIZE = 64;
char buffer[BUFFER_SIZE];
int bufferIndex = 0;

// 函数前向声明
void handleBluetoothCommand(String input);
void handleSerialCommand(String input);
void parseCoordinates();
void controlServo1BasedOnCoordinates();
void resetServos();
void graspObject();
void smoothMove(Servo &servo, int &currentPos, int targetAngle);
void moveServo(Servo &servo, int &currentPos, int targetAngle);

void setup() {
  pinMode(2, INPUT_PULLUP);  // 修改为输入模式并启用上拉电阻

  // 初始化舵机连接的引脚
  servo01.attach(5);
  servo02.attach(6);
  servo03.attach(7);
  servo04.attach(8);
  servo05.attach(9);
  servo06.attach(10);

  // 初始化蓝牙模块和串口通信
  Bluetooth.begin(9600); 
  Bluetooth.setTimeout(5);
  delay(20);
  Serial.begin(9600); // 串口通信速率
  
  // 设置舵机初始位置
  servo01.write(servo1Pos);
  servo02.write(servo2Pos);
  servo03.write(servo3Pos);
  servo04.write(servo4Pos);
  servo05.write(servo5Pos);
  servo06.write(servo6Pos);
  
  Serial.println("舵机控制系统启动！");
  Serial.println("输入格式：舵机编号 方向[+/-] 角度");
  Serial.println("例如：1+10 (舵机1顺时针移动10步)");
}

void loop() {
  // 蓝牙控制部分
  if (Bluetooth.available() > 0) {
    String input = Bluetooth.readStringUntil('\n'); // 读取蓝牙输入直到换行
    Serial.println(input);
    handleBluetoothCommand(input);
  }

  // 触发引脚检测（带防抖）
  if(digitalRead(2) == LOW && (millis() - lastTrigger > DEBOUNCE_TIME)) { 
    lastTrigger = millis();
    Serial.println("检测到触发信号，开始抓取...");
    graspObject();
    Serial.println("抓取完成");
    delay(1000);
  }

  // 串口输入控制部分
  if (Serial.available() > 0) {

    char c = Serial.read();
    if (c == '\n') {
      buffer[bufferIndex] = '\0';
      parseCoordinates();
      bufferIndex = 0;
    } 
    else if (bufferIndex < BUFFER_SIZE - 1) {
      buffer[bufferIndex++] = c;
    }
    String input = Serial.readStringUntil('\n'); // 读取一行输入
    handleSerialCommand(input);
  }
}

void parseCoordinates() {
    int values[4] = {0};
    int valueIndex = 0;
    char *start = buffer;

    while (*start && valueIndex < 4) {
        while (*start && (*start < '0' || *start > '9')) {
            start++;
        }
        if (*start) {
            int val = 0;
            while (*start >= '0' && *start <= '9') {
                val = val * 10 + (*start - '0');
                start++;
            }
            values[valueIndex++] = val;
        }
    }

    if (valueIndex >= 2) {
        x1 = values[0];
        y2 = values[1];
    }
    if (valueIndex >= 4) {
        x2 = values[2];
        y2 = values[3];
    }

    Serial.print("接收到坐标: (");
    Serial.print(x1); Serial.print(","); Serial.print(y2);
    Serial.print("), ("); Serial.print(x2); Serial.print(","); Serial.print(y2); Serial.println(")");
    Serial.println("ACK");
    controlServo1BasedOnCoordinates();
    // graspObject();
}

void controlServo1BasedOnCoordinates() {
    const int IMAGE_WIDTH = 320;
    const int IMAGE_HIGHT = 240;
    int num = (x2 - x1)/2 + x1;
    int m = 160 - num; // 假设图像中心为160
    int n = abs(m);
    int ans = 90;

    if (num > 160) {
        ans = 90 + (n * 90) / 160;
    } else {
        ans = 90 - (n * 90) / 160;
    }

    ans = constrain(ans, 0, 180);
    smoothMove(servo01, servo1Pos, ans);
}

void handleBluetoothCommand(String input) {
  input.trim();
  if (input == "000") {
    resetServos();
    return;
  }

  if (input.length() < 3) {
    Serial.println("输入格式错误");
    return;
  }

  int servoNum = input.charAt(0) - '0';
  char direction = input.charAt(1);
  int targetAngle = input.substring(2).toInt();

  if (servoNum < 1 || servoNum > 6 || (direction != '+' && direction != '-') || targetAngle < 0 || targetAngle > 180) {
    Serial.println("输入格式错误");
    return;
  }

  targetAngle = (direction == '+') ? targetAngle : -targetAngle;
  switch (servoNum) {
    case 1: moveServo(servo01, servo1Pos, targetAngle); break;
    case 2: moveServo(servo02, servo2Pos, targetAngle); break;
    case 3: moveServo(servo03, servo3Pos, targetAngle); break;
    case 4: moveServo(servo04, servo4Pos, targetAngle); break;
    case 5: moveServo(servo05, servo5Pos, targetAngle); break;
    case 6: moveServo(servo06, servo6Pos, targetAngle); break;  
    default: Serial.println("舵机编号错误");
  }
}

void resetServos() {
  servo1Pos = 90; servo2Pos = 150; servo3Pos = 160;
  servo4Pos = 0; servo5Pos = 0; servo6Pos = 0;

  servo01.write(servo1Pos);
  servo02.write(servo2Pos);
  servo03.write(servo3Pos);
  servo04.write(servo4Pos);
  servo05.write(servo5Pos);
  servo06.write(servo6Pos);

  Serial.println("所有舵机已复位！");
}

void graspObject() {
  // smoothMove(servo02, servo2Pos, 120);
  smoothMove(servo03, servo3Pos, 180);
  smoothMove(servo04, servo4Pos, 180);
  smoothMove(servo05, servo5Pos, 60);
  smoothMove(servo06, servo6Pos, 120);
  delay(10000);
  smoothMove(servo06, servo6Pos, 0);
  smoothMove(servo03, servo3Pos, 100);
  smoothMove(servo01, servo1Pos, 0);
  smoothMove(servo06, servo6Pos, 120);
  resetServos();
}

void smoothMove(Servo &servo, int &currentPos, int targetAngle) {
  int step = (targetAngle > currentPos) ? 1 : -1;
  while(currentPos != targetAngle) {
    currentPos += step;
    servo.write(constrain(currentPos, 0, 180));
    delay(speedDelay);
  }
}

void moveServo(Servo &servo, int &currentPos, int targetAngle) {
  currentPos = constrain(targetAngle, 0, 180);
  servo.write(currentPos);
  Serial.print("舵机移动到：");
  Serial.println(currentPos);
  delay(speedDelay);
}