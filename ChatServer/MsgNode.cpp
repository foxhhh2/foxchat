#include "MsgNode.h"

MsgNode::MsgNode(uint16_t max_len) :total_len_(max_len), curr_len_(0) {
	data_ = new char[total_len_ + 1]('\0');
}

MsgNode::~MsgNode() {
	if (data_) {
		delete[] data_;
	}
}

int MsgNode::set_data(const std::string& data) {
	if (data.size() > total_len_) {
		return -1;
	}
	curr_len_ = data.size();
	memcpy(data_, data.c_str(), curr_len_);
	return curr_len_;
}

int MsgNode::set_data(const char* data, uint16_t len) {
	if (len > total_len_) {
		return -1;
	}
	memcpy(data_, data, len);
	curr_len_ = len;
	return curr_len_;
}

void MsgNode::clear() {
	::memset(data_, 0, total_len_);
	curr_len_ = 0;
}

RecvNode::RecvNode(uint16_t max_len, uint16_t id) :MsgNode(max_len), msg_id_(id) {}

SendNode::SendNode(const char* data, uint16_t max_len, uint16_t id) :MsgNode(max_len + HEAD_TOTAL_LEN), msg_id_(id) {
	uint16_t id_host = asio::detail::socket_ops::host_to_network_short(msg_id_);
	::memcpy(data_, &id_host, HEAD_ID_LEN);
	uint16_t len_host = asio::detail::socket_ops::host_to_network_short(max_len);
	::memcpy(data_ + HEAD_ID_LEN, &len_host, HEAD_DATA_LEN);
	::memcpy(data_ + HEAD_TOTAL_LEN, data, max_len);
	curr_len_ = max_len + HEAD_TOTAL_LEN;
}
