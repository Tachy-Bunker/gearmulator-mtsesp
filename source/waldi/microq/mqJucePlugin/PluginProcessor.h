#pragma once

#include "jucePluginEditorLib/mtsPartProcessor.h"

namespace mqJucePlugin
{
	class AudioPluginAudioProcessor  : public jucePluginEditorLib::MtsPartProcessor
	{
	public:
	    AudioPluginAudioProcessor();

	    jucePluginEditorLib::PluginEditorState* createEditorState() override;

	    synthLib::Device* newDevice(const synthLib::DeviceCreateParams& _params) override;
		void getRemoteDeviceParams(synthLib::DeviceCreateParams& _params) const override;

	    pluginLib::Controller* createController() override;

	private:
		JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioPluginAudioProcessor)
	};
}
