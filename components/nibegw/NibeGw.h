/**
 * Copyright (c) 2010-2022 Contributors to the openHAB project
 *
 * See the NOTICE file(s) distributed with this work for additional
 * information.
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0
 *
 * SPDX-License-Identifier: EPL-2.0
 *
 * ----------------------------------------------------------------------------
 *
 * Frame format:
 * +----+---------+---------+-----+-----+----+----+-----+
 * | 5C | ADDR_HI | ADDR_LO | CMD | LEN |  DATA   | CHK |
 * +----+---------+---------+-----+-----+----+----+-----+
 *      |------------------ CHK -------------------|
 *
 *  Address (16 bit, big endian):
 *    0x0016 = SMS40
 *    0x0019 = RMU40
 *    0x0020 = MODBUS40
 *    0x41C9 - 0x48C9 = linked heat pumps 1-8
 *
 *  Checksum: XOR
 *
 * When valid data is received (checksum ok),
 *  ACK (0x06) should be sent to the heat pump.
 * When checksum mismatch,
 *  NAK (0x15) should be sent to the heat pump.
 *
 * Author: pauli.anttila@gmail.com
 *
 */
#ifndef NibeGw_h
#define NibeGw_h

#include <cstdint>
#include "esphome/components/uart/uart.h"
#include "esphome/core/gpio.h"
#include <functional>
#include <set>

using namespace esphome;

// state machine states
enum eState {
  STATE_WAIT_START,
  STATE_WAIT_START_SLAVE,
  STATE_WAIT_DATA,
  STATE_WAIT_DATA_SLAVE,
  STATE_WAIT_ACK,
};

enum eTokenType {
  RMU_WRITE_TOKEN = 0x60,
  RMU_DATA_MSG = 0x62,
  RMU_DATA_TOKEN = 0x63,
  MODBUS_DATA_MSG = 0x68,
  READ_TOKEN = 0x69,
  MODBUS_READ_RESP = 0x6A,
  WRITE_TOKEN = 0x6B,
  MODBUS_WRITE_RESP = 0x6C,
  ACCESSORY_TOKEN = 0xEE,
};

enum eStartByte {
  STARTBYTE_MASTER = 0x5c,
  STARTBYTE_SLAVE = 0xc0,
  STARTBYTE_ACK = 0x06,
  STARTBYTE_NACK = 0x15,
};

enum eParse {
  PACKET_PENDING,
  PACKET_ERR,
  PACKET_OK,
};

// message buffer for RS-485 communication. Max message length is 80 bytes + 6 bytes header
#define MAX_DATA_LEN 128

typedef std::function<void(const uint8_t *data, int len)> callback_msg_received_type;
typedef std::function<int(uint16_t address, uint8_t command, uint8_t *data)> callback_msg_token_received_type;

#define AXC40 0x05
#define SMS40 0x16
#define RMU40 0x19
#define RMU40_S1 0x19
#define RMU40_S2 0x1A
#define RMU40_S3 0x1B
#define RMU40_S4 0x1C
#define MODBUS40 0x20
#define DEH500 0x27
#define EME20 0xA4

class NibeGw {
 private:
  eState state{STATE_WAIT_START};
  bool connectionState{false};
  esphome::GPIOPin *directionPin{nullptr};
  uint8_t buffer[MAX_DATA_LEN * 2]{};  // zero-initialize
  size_t index{0};
  size_t indexSlave{0};
  esphome::uart::UARTDevice *RS485{nullptr};
  callback_msg_received_type callback_msg_received;
  callback_msg_token_received_type callback_msg_token_received;
  std::set<uint16_t> addressAcknowledge;

  uint8_t calculateChecksum(const uint8_t *data, size_t len);
  void sendData(const uint8_t *data, uint8_t len);
  void sendBegin();
  void sendEnd();
  bool shouldAckNakSend(uint16_t address);
  void handleInvalidData(uint8_t data);
  void handleCrcFailure();
  void handleMsgReceived();
  void handleDataReceived(uint8_t b);
  void handleExpectedAck(uint8_t b);
  void stateCompleteNak();
  void stateCompleteAck();
  void stateComplete(uint8_t data);

  static constexpr const char *TAG = "nibegw";
#if ESPHOME_LOG_LEVEL >= ESPHOME_LOG_LEVEL_VERBOSE
#define DEBUG_BUFFER_LEN 300
  char debug_buf[DEBUG_BUFFER_LEN];
#endif

 public:
  NibeGw(esphome::uart::UARTDevice *serial, esphome::GPIOPin *RS485DirectionPin);
  NibeGw &setCallback(callback_msg_received_type callback_msg_received,
                      callback_msg_token_received_type callback_msg_token_received);

  void connect();
  void disconnect();
  bool connected();
  bool messageStillOnProgress();
  void loop();
  eParse checkSlaveData(const uint8_t *data, size_t len);
  eParse checkMasterData(const uint8_t *data, size_t len);

  void setAcknowledge(uint16_t address, bool val) {
    if (val)
      addressAcknowledge.insert(address);
    else
      addressAcknowledge.erase(address);
  }

  void setAckModbus40Address(bool val) {
    setAcknowledge(MODBUS40, val);
  }
  void setAckSms40Address(bool val) {
    setAcknowledge(SMS40, val);
  }
  void setAckRmu40Address(bool val) {
    setAcknowledge(RMU40, val);
  }
};

#endif