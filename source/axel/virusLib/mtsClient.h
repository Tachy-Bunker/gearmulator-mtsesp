#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>

struct MTSClient;

namespace virusLib
{
	class MtsClient
	{
	public:
		enum class Mode : uint8_t { Off, NoteOn, Continuous };
		MtsClient();
		std::string status() const;
		void parse(const uint8_t* data, int length);
		MTSClient* get() const { return m_client.get(); }
		std::atomic<Mode> mode{Mode::Continuous};
		std::atomic<uint8_t> partsPerSound{16};
	private:
		std::shared_ptr<MTSClient> m_client;
		mutable std::mutex m_localTableMutex;
	};
}
