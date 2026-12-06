#pragma once

#include "const.h"

class MsgNode {
public:
	MsgNode(uint16_t max_len);
	virtual ~MsgNode();

	int set_data(const std::string& data);
	int set_data(const char* data, uint16_t len);
	void clear();
	uint16_t size()const { return curr_len_; }
	uint16_t max_size()const { return total_len_; }
	const char* data()const { return data_; }
	char* data() { return data_; }

protected:
	uint16_t curr_len_;
	uint16_t total_len_;
	char* data_;
};

class RecvNode :public MsgNode {
public:
	RecvNode(uint16_t max_len, uint16_t id);

	uint16_t msg_id_;
};

class SendNode :public MsgNode {
public:
	SendNode(const char* data, uint16_t max_len, uint16_t id);

	uint16_t msg_id_;
};
