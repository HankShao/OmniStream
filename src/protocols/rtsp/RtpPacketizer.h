#ifndef OMNISTREAM_PROTOCOLS_RTP_PACKETIZER_H
#define OMNISTREAM_PROTOCOLS_RTP_PACKETIZER_H

#include "../../../include/OmniStream.h"
#include <vector>
#include <cstdint>
#include <cstring>
#include <arpa/inet.h>

namespace OmniStream {
namespace Protocols {



class RtpPacketizer {
public:
    static std::vector<std::vector<uint8_t>> PackH264(const MediaFrame::Ptr& frame, uint16_t& seq, uint32_t ssrc) {
        if (frame->data.empty()) return {};

        uint8_t nalu_type = frame->data[0] & 0x1f;

        // 如果是 SPS、PPS 或者数据小于 MTU（1400），走单包发送，效率更高
        if (nalu_type == 7 || nalu_type == 8 ||  frame->data.size() < 1400) {
            return PackSingleNAL(frame, seq, ssrc);
        }else {
            // 大包走 FU-A 分片模式
            return PackFUA(frame, seq, ssrc);
        }
    }

private:
    /**
     * @brief 将 H.264 NALU 封装为一个 RTP 包（Single NAL Unit Mode）
     * @param frame 原始媒体帧
     * @param seq 序列号引用（内部自增）
     * @param ssrc 同步源标识
     * @return 包含单个 RTP 包的合集
     */
    static std::vector<std::vector<uint8_t>> PackSingleNAL(const MediaFrame::Ptr& frame, uint16_t& seq, uint32_t ssrc) {
        std::vector<std::vector<uint8_t>> packets;
        if (!frame || frame->data.empty()) return packets;

        size_t nalu_size = frame->data.size();
        uint8_t nalu_type = frame->data[0] & 0x1f;

        // 1. 构造包容器，预留 12 字节 RTP 头部空间
        std::vector<uint8_t> packet;
        packet.resize(12 + nalu_size);

        // 2. 填充 RTP 固定头部（RFC 3550）
        // Byte 0: V=2, P=0, X=0, CC=0 -> 0x80
        packet[0] = 0x80;

        // Byte 1: Marker(M) 和 Payload Type (PT)
        // 工业逻辑：对于 H.264，如果该 NALU 是一个 Access Unit（访问单元）的结束，M 位设为1
        // 一般来说：SPS（7）\PPS（8）\SEI（6） 设为 0；I/P帧（1-5）如果能单包发送，说明它就是该帧的结束，设为 1
        bool marker = (nalu_type >= 1 && nalu_type <= 5);
        packet[1] = (marker? 0x80:0x00) | 96; // 96 是我们 SDP 中定义的动态负载类型

        // Byte 2-3：序列号（seq） - 大端序
        uint16_t net_seq = htons(seq++);
        std::memcpy(&packet[2], &net_seq, 2);

        // Byte 4-7: 时间戳（Timestamp） - 大端序
        uint32_t net_ts = htonl(frame->timestamp);
        std::memcpy(&packet[4], &net_ts, 4);

        // Byte 8-11: SSRC - 大端序
        uint32_t net_ssrc = htonl(ssrc);
        std::memcpy(&packet[8], &net_ssrc, 4);

        // 3. 填充载荷（payload）
        // 直接将整个 NALU （包括 Header）拷贝到 RTP 头部之后
        std::memcpy(&packet[12], frame->data.data(), nalu_size);

        packets.push_back(std::move(packet));
        return packets;
    }

    /**
     * @brief 将 H.264 NALU 打包为多个 RTP 数据包
     * @param frame 原始媒体帧
     * @param seq 序列号引用（内部自增）
     * @param ssrc 同步源标识
     * @return 打包好的RTP数据包集合
     */
    static std::vector<std::vector<uint8_t>> PackFUA(const MediaFrame::Ptr& frame, uint16_t& seq, uint32_t ssrc) {
        std::vector<std::vector<uint8_t>> packets;
        if (!frame || frame->data.empty())
            return packets;
        const uint8_t* nalu_ptr = frame->data.data();
        size_t nalu_size = frame->data.size();
        uint32_t timestamp = frame->timestamp;

        // 工业标准 MTU 通常设为 1400，预留足够空间给 IP/UDP/RTP 头部防止分片
        const size_t MAX_RTP_PAYLOAD_SIZE = 1400;

        // 1. Single NAL Unit 模式（长度 <= MTU）
        if (nalu_size <= MAX_RTP_PAYLOAD_SIZE) {
            std::vector<uint8_t> packet;
            packet.reserve(12 + nalu_size);

            // 填充 RTP 头部（12 字节）
            // Marker 位在 Single NAL 模式下通常设为 1 (一帧结束)
            FillRtpHeader(packet, true, seq++, timestamp, ssrc);

            // 载荷直接拷贝整个 NALU
            packet.insert(packet.end(), nalu_ptr, nalu_ptr + nalu_size);
            packets.push_back(std::move(packet));
        }
        // 2. FU-A 分片模式（长度 > MTU）
        else{
            uint8_t nalu_header = nalu_ptr[0];
            uint8_t nri = nalu_header & 0x60;   // 重要性指示
            uint8_t type = nalu_header & 0x1F;  // 原 NALU 类型

            const uint8_t* payload_ptr = nalu_ptr + 1;  // 跳过 NALU_Header
            size_t payload_left = nalu_size - 1;

            while (payload_left > 0) {
                size_t current_chunk_size = (payload_left > MAX_RTP_PAYLOAD_SIZE)?MAX_RTP_PAYLOAD_SIZE:payload_left;
                bool is_last_chunk = (payload_left <= MAX_RTP_PAYLOAD_SIZE);

                std::vector<uint8_t> packet;
                packet.reserve(12 + 2 + current_chunk_size);   //RTPHeader(12) + FU_Indicator(1) + FU_Header(1) + Payload

                // 填充 RTP 头部
                // 只有最后一个分片 Marker 设为 1
                FillRtpHeader(packet, is_last_chunk, seq++, timestamp, ssrc);

                // 填充 FU Indicator： [F | NRI | Type(28)]
                packet.push_back(nri | 28);
                
                // 填充 FU Header：[S | E | R | Type]
                uint8_t fu_header = type;
                if (payload_ptr == nalu_ptr + 1)
                    fu_header |= 0x80;    // Start bit
                if (is_last_chunk)
                    fu_header |= 0x40;    // End bit
                packet.push_back(fu_header);

                // 填充载荷数据
                packet.insert(packet.end(), payload_ptr, payload_ptr + current_chunk_size);
                packets.push_back(std::move(packet));

                payload_ptr += current_chunk_size;
                payload_left -= current_chunk_size;
            }
        }
        return packets;
    }

    /**
     * @brief 构造 RTP 包固定头部（RFC 3550）
     */
    static void FillRtpHeader(std::vector<uint8_t>& packet, bool marker, uint16_t seq, uint32_t timestamp, uint32_t ssrc) {
        packet.resize(12);

        // Byet 0: V=2, P=0, X=0, CC=0 -> 1000 0000 -> 0x80
        packet[0] = 0x80;

        // Byte 1: M, PT(Payload Type). H264 = 96
        packet[1] = (marker?0x80:0x00) | 96;

        // Byte 2-3: Sequence Number（网络字节序）
        uint16_t n_seq = htons(seq);
        std::memcpy(&packet[2], &n_seq, 2);

        // Byte 4-7: Timestamp（网络字节序）
        uint32_t n_ts = htonl(timestamp);
        std::memcpy(&packet[4], &n_ts, 4);

        // Byte 8-11: SSRC（网络字节序）
        uint32_t n_ssrc = htonl(ssrc);
        std::memcpy(&packet[8], &n_ssrc, 4);
    }
};


} // namespace Protocols
} // namespace OmniStream
#endif
