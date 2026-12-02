#pragma once

#include "pluginEditor.h"
#include "pluginProcessor.h"
#include "baseLib/binarystream.h"
#include "juceRmlUi/rmlEventListener.h"
#include "synthLib/mtsPartDevice.h"

namespace jucePluginEditorLib
{
	class MtsPartProcessor : public Processor
	{
	public:
		using Processor::Processor;

		template<class Engine> synthLib::Device* createTunedDevice(const synthLib::DeviceCreateParams& params,
			synthLib::MtsPartRouter::PitchBend curve = nullptr)
		{
			return new synthLib::MtsPartDevice<Engine>(params, m_mode, curve);
		}

		void prepareToPlay(double rate, int blockSize) override
		{
			Processor::prepareToPlay(rate, blockSize);
			applyQuality();
		}

		void setNonRealtime(bool offline) noexcept override
		{
			if (offline == isNonRealtime()) return;
			Processor::setNonRealtime(offline);
			if (getHostSamplerate() > 0) applyQuality();
		}

		void bindMenus(Editor& editor)
		{
			auto bind = [&](const char* id, bool tuning)
			{
				if (auto* button = editor.findChild(id, false))
					juceRmlUi::EventListener::AddClick(button, [this, button, tuning]
					{
						m_menu = std::make_shared<juceRmlUi::Menu>();
						if (tuning)
						{
							using Mode = synthLib::PartTuningMode;
							{
								const juce::ScopedLock lock(getCallbackLock());
								if (auto* device = dynamic_cast<synthLib::PartTuningStatus*>(getPlugin().getDevice()))
									m_menu->addEntry(device->tuningStatus(), false, false, {});
							}
							m_menu->addSeparator();
							for (const auto& entry : {std::pair{"Continuous retuning", Mode::Continuous}, {"Tune at note-on", Mode::NoteOn}, {"Native parts and polyphony", Mode::Native}})
								m_menu->addEntry(entry.first, m_mode->load() == entry.second, [this, mode=entry.second]
								{
									m_mode->store(mode);
									notifySettingsChanged();
								});
						}
						else
						{
							m_menu->addEntry("Realtime Quality", false, false, {});
							const std::array<const char*, 3> labels{"Full", "Faster", "Ultrafast"};
							for (uint8_t i = 0; i < labels.size(); ++i)
								m_menu->addEntry(labels[i], i == 0 || canModifyDspClock(), i == m_quality, [this, i]
								{
									const juce::ScopedLock lock(getCallbackLock());
									m_quality = i;
									applyQuality();
									notifySettingsChanged();
								});
							m_menu->addSeparator();
							m_menu->addEntry("Export Quality", false, false, {});
							m_menu->addEntry("Full (native device rate)", true, true, [] {});
							m_menu->addEntry("2x", false, false, {});
							m_menu->addEntry("4x", false, false, {});
						}
						m_menu->open(button, button->GetAbsoluteOffset(Rml::BoxArea::Border), 16);
					});
			};
			bind("MTSESP", true);
			bind("Performance", false);
		}
	protected:
		void saveChunkData(baseLib::BinaryStream& stream) override
		{
			Processor::saveChunkData(stream);
			baseLib::ChunkWriter chunk(stream, "MTSP", 1);
			stream.write(static_cast<uint8_t>(m_mode->load()));
			stream.write(m_quality.load());
		}

		void loadChunkData(baseLib::ChunkReader& reader) override
		{
			Processor::loadChunkData(reader);
			reader.add("MTSP", 1, [this](baseLib::BinaryStream& stream, uint32_t)
			{
				const auto mode = stream.read<uint8_t>();
				const auto quality = stream.read<uint8_t>();
				if (mode <= 2 && quality <= 2)
				{
					m_mode->store(static_cast<synthLib::PartTuningMode>(mode));
					m_quality = quality;
					if (getHostSamplerate() > 0) applyQuality();
				}
			});
		}
	private:
		void applyQuality()
		{
			const std::array<uint32_t, 3> caps{0,68,50};
			getPlugin().setRenderClockLimit(isNonRealtime() ? 0 : caps[m_quality]);
		}
		void notifySettingsChanged()
		{
			updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
		}
		std::shared_ptr<std::atomic<synthLib::PartTuningMode>> m_mode =
			std::make_shared<std::atomic<synthLib::PartTuningMode>>(synthLib::PartTuningMode::Continuous);
		std::atomic<uint8_t> m_quality{0};
		std::shared_ptr<juceRmlUi::Menu> m_menu;
	};
}
