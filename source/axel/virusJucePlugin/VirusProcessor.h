#pragma once

#include <array>
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>

#include "synthLib/plugin.h"
#include "virusLib/device.h"

#include "baseLib/event.h"

#include "jucePluginEditorLib/pluginProcessor.h"

namespace virus
{
	class VirusProcessor : public jucePluginEditorLib::Processor
	{
	public:
	    VirusProcessor(const BusesProperties& _busesProperties, const juce::PropertiesFile::Options& _configOptions, const pluginLib::Processor::Properties& _properties, virusLib::DeviceModel _defaultModel);
	    ~VirusProcessor() override;

	    void processBpm(float _bpm) override;
		virusLib::MtsClient& tuning() { return *m_mts; }
		enum class Quality : uint8_t { Full, Faster, Ultrafast };
		struct QualityOption
		{
			float rate = 0;
			bool available = false;
			uint32_t clockLimit = 0;
		};
		QualityOption qualityOption(bool offline, Quality choice) const;
		Quality quality(bool offline) const { return (offline ? m_exportQuality : m_realtimeQuality).load(); }
		bool usesPerformanceSettings() const { return m_usePerformance.load(); }
		void setQuality(bool offline, Quality choice);
		void useManualSamplerate(float rate);
		bool loadCustomData(const std::vector<uint8_t>& data) override;
		void setNonRealtime(bool offline) noexcept override;
		void prepareToPlay(double sampleRate, int blockSize) override;
		void saveChunkData(baseLib::BinaryStream& stream) override;
		void loadChunkData(baseLib::ChunkReader& reader) override;

		// _____________
		//

		std::string getRomName() const
	    {
	        const auto* rom = getSelectedRom();
	        if(!rom)
				return "<invalid>";
	        return juce::File(juce::String(rom->getFilename())).getFileNameWithoutExtension().toStdString();
	    }

	    const virusLib::ROMFile* getSelectedRom() const
		{
	        return getRom(getFirmwareIndex());
		}

	    virusLib::DeviceModel getModel() const
	    {
	        auto* rom = getSelectedRom();
			return rom ? rom->getModel() : virusLib::DeviceModel::Invalid;
	    }

	    uint32_t getPartCount() const
	    {
		    return getModel() == virusLib::DeviceModel::Snow ? 4 : 16;
	    }

	protected:
	    // _findRoms is called again by a reboot that the user asks for
	    void postConstruct(std::function<std::vector<virusLib::ROMFile>()> _findRoms);

	    // _____________
		//
	private:
		void configureQuality();
		std::atomic<Quality> m_realtimeQuality{Quality::Full}, m_exportQuality{Quality::Full};
		std::atomic<bool> m_usePerformance{true};
		std::array<QualityOption, 2> m_profiles{};
		void applyQuality(bool offline);
		const virusLib::ROMFile* getRom(uint32_t _index) const;
		std::vector<std::string> findNewFirmwareImages() override;

	    synthLib::Device* newDevice(const synthLib::DeviceCreateParams& _params) override;
		void getRemoteDeviceParams(synthLib::DeviceCreateParams& _params) const override;

	    pluginLib::Controller* createController() override;

		void zynthianExportLv2Presets() const;
		void exportLv2Presets(const virusLib::ROMFile& _rom, const std::string& _rootPath) const;

	    //==============================================================================
		JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VirusProcessor)

		std::function<std::vector<virusLib::ROMFile>()> m_findRoms;
		// Append only, each ROM in an allocation of its own: the loader thread of the patch manager and the audio thread
		// use the selected one while a reboot appends the ROMs it found
		std::vector<std::unique_ptr<const virusLib::ROMFile>> m_roms;
		mutable std::mutex					m_romsMutex;
	    const virusLib::DeviceModel			m_defaultModel;
		std::shared_ptr<virusLib::MtsClient> m_mts = std::make_shared<virusLib::MtsClient>();

		baseLib::EventListener<uint32_t>	m_onFirmwareChanged;
	};
}
