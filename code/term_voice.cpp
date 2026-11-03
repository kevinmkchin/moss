// term: reading a claude reply aloud (AppOutput.speak_*): Windows' speech synthesis on its own thread. Dictation is
// Claude Code's own (its /voice), driven by the app. (Included from term_cxx.cpp.)
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Media.Core.h>
#include <winrt/Windows.Media.Playback.h>
#include <winrt/Windows.Media.SpeechSynthesis.h>
#include <winrt/Windows.Storage.Streams.h>
#include <memory>
#include <string>

static struct {
    HANDLE speech = NULL;                // the thread reading aloud
    HANDLE speech_stop = NULL;
} g_Voice;

struct VoiceSpeech { std::string text; HANDLE stop; };

static DWORD WINAPI VoiceReadAloud(void *Arg)
{
    std::unique_ptr<VoiceSpeech> speech((VoiceSpeech *)Arg);
    winrt::init_apartment(winrt::apartment_type::multi_threaded);
    try {
        winrt::Windows::Media::SpeechSynthesis::SpeechSynthesizer synth;
        auto stream = synth.SynthesizeTextToStreamAsync(winrt::to_hstring(speech->text)).get();
        winrt::Windows::Media::Playback::MediaPlayer player;
        HANDLE ended = CreateEventW(NULL, TRUE, FALSE, NULL);
        player.MediaEnded([ended](auto const &, auto const &) { SetEvent(ended); });
        player.MediaFailed([ended](auto const &, auto const &) { SetEvent(ended); });
        player.Source(winrt::Windows::Media::Core::MediaSource::CreateFromStream(stream, stream.ContentType()));
        player.Play();
        HANDLE events[2] = { ended, speech->stop };
        WaitForMultipleObjects(2, events, FALSE, INFINITE);
        player.Close();
        CloseHandle(ended);
    } catch (winrt::hresult_error const &e) {
        Logf("voice", "read aloud failed (0x%08X): %s", (unsigned)e.code(), winrt::to_string(e.message()).c_str());
    }
    return 0;
}

extern "C" void Voice_SpeakStop(void)
{
    if (!g_Voice.speech) return;
    SetEvent(g_Voice.speech_stop);
    WaitForSingleObject(g_Voice.speech, INFINITE);
    CloseHandle(g_Voice.speech);
    CloseHandle(g_Voice.speech_stop);
    g_Voice.speech = NULL;
    g_Voice.speech_stop = NULL;
}

extern "C" void Voice_Speak(String text)
{
    Voice_SpeakStop();
    if (!text.count) return;
    VoiceSpeech *speech = new VoiceSpeech{ std::string((const char *)text.data, (size_t)text.count), CreateEventW(NULL, TRUE, FALSE, NULL) };
    HANDLE thread = CreateThread(NULL, 0, VoiceReadAloud, speech, 0, NULL);
    if (!thread) {
        CloseHandle(speech->stop);
        delete speech;
        return;
    }
    g_Voice.speech = thread;
    g_Voice.speech_stop = speech->stop;
}
