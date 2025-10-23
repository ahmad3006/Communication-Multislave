// node.ino  (ESP32) -- set nodeName = "Irfan" or "Sinta"
#include "painlessMesh.h"
#include <ArduinoJson.h>

#define   MESH_PREFIX     "KRSTI_MESH"
#define   MESH_PASSWORD   "dance123"
#define   MESH_PORT       5555

painlessMesh  mesh;

String nodeName = "Irfan"; // <-- ganti "Irfan" atau "Sinta"

unsigned long timeOffset = 0; // master_ts - millis()

struct Cmd {
  String id;
  String cmd;
  unsigned long execTs; // epoch ms
  unsigned long dur;    // ms
};

std::vector<Cmd> cmdQueue;

struct Running {
  String id;
  String cmd;
  unsigned long endTs;
};
std::vector<Running> runningList;

void performAction(const String &c) {
  // map perintah ke aksi nyata. Ubah sesuai servo/motor/LED kamu.
  if (c == "LED_ON") {
    digitalWrite(2, HIGH); // onboard LED
  } else if (c == "LED_OFF") {
    digitalWrite(2, LOW);
  } else {
    // placeholder: print command
    Serial.print("Action: "); Serial.println(c);
  }
}

void stopAction(const String &c) {
  if (c == "LED_ON") {
    digitalWrite(2, LOW);
  }
  // lainnya tidak-blocking
}

unsigned long nowEpochMs() {
  return millis() + timeOffset;
}

void receivedCallback(uint32_t from, String &msg) {
  Serial.printf("Received from %u: %s\n", from, msg.c_str());
  StaticJsonDocument<512> doc;
  DeserializationError err = deserializeJson(doc, msg);
  if (err) {
    Serial.println("JSON parse error");
    return;
  }

  const char* type = doc["type"];
  if (!type) return;

  if (strcmp(type, "sync") == 0) {
    unsigned long masterTs = doc["time"];
    unsigned long localMs = millis();
    timeOffset = (long)masterTs - (long)localMs;
    Serial.printf("Sync set. offset=%ld\n", timeOffset);
  } else if (strcmp(type, "cmd") == 0) {
    Cmd c;
    c.id = String((const char*)doc["id"]);
    c.cmd = String((const char*)doc["cmd"]);
    c.execTs = (unsigned long)doc["ts"];
    c.dur = (unsigned long)doc["dur"];
    cmdQueue.push_back(c);
    // send ACK back
    StaticJsonDocument<128> ack;
    ack["type"] = "ack";
    ack["id"] = c.id;
    ack["from"] = nodeName;
    String out; serializeJson(ack, out);
    mesh.sendBroadcast(out);
  } else if (strcmp(type, "cmd_batch") == 0) {
    // expect array "seq"
    if (doc.containsKey("seq")) {
      for (JsonVariant v : doc["seq"].as<JsonArray>()) {
        Cmd c;
        c.id = String((const char*)v["id"]);
        c.cmd = String((const char*)v["cmd"]);
        c.execTs = (unsigned long)v["ts"];
        c.dur = (unsigned long)v["dur"];
        cmdQueue.push_back(c);
      }
      // ack batch
      StaticJsonDocument<64> ack;
      ack["type"]="ack_batch";
      ack["from"]=nodeName;
      String out; serializeJson(ack, out);
      mesh.sendBroadcast(out);
    }
  }
}

void executeQueue() {
  unsigned long t = nowEpochMs();
  // execute those whose time has come
  for (int i = (int)cmdQueue.size()-1; i >= 0; --i) {
    Cmd &c = cmdQueue[i];
    if (t >= c.execTs) {
      // start action, add to runningList
      Running r;
      r.id = c.id;
      r.cmd = c.cmd;
      r.endTs = t + c.dur;
      performAction(c.cmd);
      runningList.push_back(r);
      // remove from queue
      cmdQueue.erase(cmdQueue.begin() + i);

      Serial.printf("Started %s id=%s now=%lu dur=%lu\n", c.cmd.c_str(), c.id.c_str(), t, c.dur);
    }
  }

  // check runningList for finished actions
  for (int i = (int)runningList.size()-1; i >= 0; --i) {
    if (nowEpochMs() >= runningList[i].endTs) {
      stopAction(runningList[i].cmd);
      // optionally broadcast DONE state
      StaticJsonDocument<128> st;
      st["type"]="done";
      st["id"]=runningList[i].id;
      st["from"]=nodeName;
      String out; serializeJson(st, out);
      mesh.sendBroadcast(out);

      Serial.printf("Finished %s id=%s\n", runningList[i].cmd.c_str(), runningList[i].id.c_str());
      runningList.erase(runningList.begin() + i);
    }
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(2, OUTPUT);
  digitalWrite(2, LOW);

  mesh.setDebugMsgTypes( ERROR | STARTUP ); 
  mesh.init(MESH_PREFIX, MESH_PASSWORD, MESH_PORT);
  mesh.onReceive(&receivedCallback);
  Serial.println("Node ready: " + nodeName);
}

void loop() {
  mesh.update();
  executeQueue();
}

