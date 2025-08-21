#include <SoftwareSerial.h>
#include <Servo.h>

Servo servo01;
Servo servo02;
Servo servo03;
Servo servo04;
Servo servo05;
Servo servo06;

SoftwareSerial Bluetooth(12, 13); // Arduino(RX, TX) - HC-05 Bluetooth (TX, RX)

#define led 14

// 位置变量
int servo1Pos, servo2Pos, servo3Pos, servo4Pos, servo5Pos, servo6Pos;
int servo1PPos = 90, servo2PPos = 100, servo3PPos = 120;
int servo4PPos = 95, servo5PPos = 60, servo6PPos = 110;

// 存储位置
int servo01SP[50], servo02SP[50], servo03SP[50];
int servo04SP[50], servo05SP[50], servo06SP[50];

// 系统参数
int speedDelay = 20;
int index = 0;
int dataIn;
int m = 0;

void setup() {
  pinMode(led, OUTPUT);
  servo01.attach(5);
  servo02.attach(6);
  servo03.attach(7);
  servo04.attach(8);
  servo05.attach(9);
  servo06.attach(10);
  
  Bluetooth.begin(38400);
  Bluetooth.setTimeout(5);
  Serial.begin(38400);
  
  // 初始化位置
  updateAllServos();
  printWelcomeMessage();
}

void loop() {
  // 蓝牙输入处理
  if (Bluetooth.available() > 0) {
    dataIn = Bluetooth.read();
    processInput(dataIn);
  }

  // 串口输入处理（新增字符串指令支持）
  if (Serial.available() > 0) {
    String input = Serial.readStringUntil('\n');
    input.trim();
    
    // 角度指令处理
    if (input.startsWith("S")) {
      processAngleCommand(input);
    } 
    // 数字指令处理
    else if (input.length() > 0) {
      dataIn = input.toInt();
      if(dataIn != 0) processInput(dataIn);
    }
  }

  // 机械臂控制
  controlServos();

  // 保存/执行指令
  handleSpecialCommands();

  // 电池监测
  monitorBattery();
}
// 在monitorBattery()函数前添加以下函数定义
void handleSpecialCommands() {
  // 保存位置指令
  if (m == 12) {
    savePosition();
    m = 0;
  }

  // 运行动作指令
  if (m == 14) {
    runSavedSteps();
    m = 0;
  }
  // 复位到初始位置指令（新增）
  if (m == 13) {
    resetToInitial();
    m = 0;
  }
}
// 新增角度指令处理函数
void processAngleCommand(String cmd) {
  cmd = cmd.substring(1); // 移除'S'
  int spaceIndex = cmd.indexOf(' ');
  
  if (spaceIndex == -1) {
    Serial.println("错误格式！正确格式：S[1-6] [0-180]");
    return;
  }
  
  int servoNum = cmd.substring(0, spaceIndex).toInt();
  int angle = cmd.substring(spaceIndex+1).toInt();
  
  if (servoNum < 1 || servoNum > 6) {
    Serial.println("无效舵机编号（1-6）");
    return;
  }
  
  angle = constrain(angle, 0, 180);
  
  // 更新对应舵机位置
  switch(servoNum) {
    case 1: 
      servo1PPos = angle;
      servo01.write(servo1PPos);
      break;
    case 2: 
      servo2PPos = angle;
      servo02.write(servo2PPos);
      break;
    case 3: 
      servo3PPos = angle;
      servo03.write(servo3PPos);
      break;
    case 4: 
      servo4PPos = angle;
      servo04.write(servo4PPos);
      break;
    case 5: 
      servo5PPos = angle;
      servo05.write(servo5PPos);
      break;
    case 6: 
      servo6PPos = angle;
      servo06.write(servo6PPos);
      break;
  }
  
  Serial.print("舵机");
  Serial.print(servoNum);
  Serial.print(" 已设置到：");
  Serial.println(angle);
}

// 原有函数保持不变，以下是需要修改的部分
void processInput(int input) {
  if (input >= 0 && input <= 27) {
    m = input;
  }
  else if (input > 101 && input < 250) {
    speedDelay = input / 10;
    Serial.print("速度设置为：");
    Serial.println(speedDelay);
  }
}

// 新增辅助函数
void updateAllServos() {
  servo01.write(servo1PPos);
  servo02.write(servo2PPos);
  servo03.write(servo3PPos);
  servo04.write(servo4PPos);
  servo05.write(servo5PPos);
  servo06.write(servo6PPos);
}

// 新增复位函数（放在loop()函数之后）
void resetToInitial() {
  const int initialPositions[] = {90, 100, 120, 95, 60, 110};
  
  // 移动每个舵机到初始位置
  moveServo(servo01, servo1PPos, initialPositions[0]);
  moveServo(servo02, servo2PPos, initialPositions[1]);
  moveServo(servo03, servo3PPos, initialPositions[2]);
  moveServo(servo04, servo4PPos, initialPositions[3]);
  moveServo(servo05, servo5PPos, initialPositions[4]);
  moveServo(servo06, servo6PPos, initialPositions[5]);

  // 强制更新位置变量
  servo1PPos = initialPositions[0];
  servo2PPos = initialPositions[1];
  servo3PPos = initialPositions[2];
  servo4PPos = initialPositions[3];
  servo5PPos = initialPositions[4];
  servo6PPos = initialPositions[5];
  
  updateAllServos();
  Serial.println("已复位到初始位置");
}

// 修改欢迎信息（在printWelcomeMessage()函数中）
void printWelcomeMessage() {
  Serial.println("==== 机械臂控制系统 ====");
  Serial.println("指令说明：");
  Serial.println("数字指令 0-27: 实时控制");
  Serial.println("S[1-6] [角度]: 直接设置角度（示例：S1 90）");
  Serial.println("101-249: 速度调节（值越大越慢）");
  Serial.println("12: 保存当前位置");
  Serial.println("13: 复位到初始位置");  // 新增
  Serial.println("14: 执行存储动作");
  Serial.println("=======================");
}
// 其余原有函数保持不变...
// (controlServos, updateServo, savePosition, runSavedSteps, moveServo, monitorBattery)
void controlServos() {
  // 伺服1控制
  while (m == 16) { servo1PPos++; updateServo(servo01, servo1PPos); }
  while (m == 17) { servo1PPos--; updateServo(servo01, servo1PPos); }
  
  // 伺服2控制（注意原控制方向）
  while (m == 19) { servo2PPos++; updateServo(servo02, servo2PPos); }
  while (m == 18) { servo2PPos--; updateServo(servo02, servo2PPos); }

  // 伺服3控制 
  while (m == 20) { servo3PPos++; updateServo(servo03, servo3PPos); }
  while (m == 21) { servo3PPos--; updateServo(servo03, servo3PPos); }

  // 伺服4控制（注意原控制方向）
  while (m == 23) { servo4PPos++; updateServo(servo04, servo4PPos); }
  while (m == 22) { servo4PPos--; updateServo(servo04, servo4PPos); }

  // 伺服5控制
  while (m == 25) { servo5PPos++; updateServo(servo05, servo5PPos); }
  while (m == 24) { servo5PPos--; updateServo(servo05, servo5PPos); }

  // 伺服6控制
  while (m == 26) { servo6PPos++; updateServo(servo06, servo6PPos); }
  while (m == 27) { servo6PPos--; updateServo(servo06, servo6PPos); }
}

void updateServo(Servo &servo, int &position) {
  // 实时检测输入
  if (Bluetooth.available() > 0 || Serial.available() > 0) {
    m = 0; // 中断当前操作
    return;
  }
  position = constrain(position, 0, 180);
  servo.write(position);
  delay(speedDelay);
}

void savePosition() {
  if(index < 50){
    servo01SP[index] = servo1PPos;
    servo02SP[index] = servo2PPos;
    servo03SP[index] = servo3PPos;
    servo04SP[index] = servo4PPos;
    servo05SP[index] = servo5PPos;
    servo06SP[index] = servo6PPos;
    index++;
    Serial.print("Position ");
    Serial.print(index);
    Serial.println(" saved");
  }
}

void runSavedSteps() {
  Serial.println("Running saved steps...");
  for (int i = 0; i < index; i++) {
    moveServo(servo01, servo1PPos, servo01SP[i]);
    moveServo(servo02, servo2PPos, servo02SP[i]);
    moveServo(servo03, servo3PPos, servo03SP[i]);
    moveServo(servo04, servo4PPos, servo04SP[i]);
    moveServo(servo05, servo5PPos, servo05SP[i]);
    moveServo(servo06, servo6PPos, servo06SP[i]);
  }
}

void moveServo(Servo &servo, int &currentPos, int targetPos) {
  while (currentPos != targetPos) {
    currentPos += (targetPos > currentPos) ? 1 : -1;
    servo.write(constrain(currentPos, 0, 180));
    delay(speedDelay);
    
    // 实时中断检测
    if (Bluetooth.available() > 0 || Serial.available() > 0) {
      return;
    }
  }
}

void monitorBattery() {
  int sensorValue = analogRead(A0);
  float voltage = sensorValue * (5.0 / 1023.00) * 3;
  digitalWrite(led, voltage < 11 ? HIGH : LOW);
}