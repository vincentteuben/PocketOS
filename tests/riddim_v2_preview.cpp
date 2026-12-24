//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - riddim v2 preview
//

// Includes
#include "../src/apps/riddim/v2/preview.h"
#include <cassert>
#include <cstdio>
#include <vector>
using namespace riddim::v2;

static bool resolve( void* user, SampleId, PcmAsset& out ) {
    out = *static_cast<PcmAsset*>( user );
    return true;
}

int main() {
    static constexpr uint8_t wav[] = { 'R', 'I', 'F', 'F', 40, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't',
        ' ', 16, 0, 0, 0, 1, 0, 1, 0, 0x80, 0x3e, 0, 0, 0x00, 0x7d, 0, 0, 2, 0, 16, 0, 'd', 'a', 't', 'a', 4,
        0, 0, 0, 0x00, 0x80, 0xff, 0x7f };
    WavInfo info{};
    int16_t decoded[2]{};

    assert( decodeWav( wav, sizeof( wav ), decoded, 2, info ) == Result::Ok );
    assert( decoded[0] == -32768 && decoded[1] == 32767 && info.rate == 16000 && info.frames == 2 );
    assert( inspectWav( wav, sizeof( wav ) - 1, info ) == Result::Invalid );

    PcmAsset asset{ decoded, 2, 16000, 1 };
    Sample sample{};

    sample.id = { 1 };
    sample.name.assign( "Kick" );
    sample.asset.assign( "kick" );
    sample.frames = 2;
    sample.sample_rate = 16000;

    SamplePatch patch{};
    patch.sample = sample.id;
    patch.end_frame = 2;
    patch.mode = SampleMode::Loop;
    patch.release_ms = 1;

    SampleRuntime sr;
    assert( sr.prepare( { 16000 }, patch, sample, asset, 4 ) == Result::Ok );
    assert( sr.noteOn( { 1 }, 60, 127, 0 ) == Result::Ok );

    StereoFrame frames[32]{};
    sr.render( frames, 4 );
    assert( frames[0].left < 0 && frames[1].left > 0 && frames[2].left == frames[0].left );
    sr.noteOff( { 1 }, 4 );
    sr.render( frames, 16 );
    assert( !sr.active() );

    SongStore song;
    Instrument inst{};

    inst.name.assign( "Bass" );
    inst.synth.envelope = { 0, 0, 1000, 10 };

    InstrumentId iid{};
    assert( song.addInstrument( inst, iid ) == Result::Ok );

    Channel channel{};
    channel.name.assign( "Bass" );
    channel.instrument = iid;

    ChannelId cid{};
    assert( song.addChannel( channel, cid ) == Result::Ok );

    Pattern pattern{};
    pattern.name.assign( "P01" );

    PatternId pid{};
    assert( song.addPattern( pattern, pid ) == Result::Ok );
    assert( song.putEvent( pid, { cid, 0, EventType::Note, 60, 100, 24 } ) == Result::Ok );
    assert( song.putEvent( pid, { cid, 24, EventType::Note, 60, 100, 24 } ) == Result::Ok );

    PreviewRenderer renderer;
    std::vector<int16_t> pcm( PreviewRenderer::max_frames * 2 );
    PreviewReport report{};

    assert( renderer.render( song, pid, false, true, pcm.data(), PreviewRenderer::max_frames, report ) ==
        Result::Ok );
    assert( report.frames == 25600 && report.master.available && report.master.peak_left_centidbfs > -9600 );
    channel.id = cid;
    channel.mix.pan_permille = -1000;
    assert( song.updateChannel( channel ) == Result::Ok );
    assert( renderer.render( song, pid, false, false, pcm.data(), PreviewRenderer::max_frames, report ) ==
        Result::Ok );

    for ( size_t n = 0; n < report.frames; ++n )
        assert( pcm[n * 2 + 1] == 0 );

    channel.mix.mute = true;
    assert( song.updateChannel( channel ) == Result::Ok );
    assert( renderer.render( song, pid, false, false, pcm.data(), PreviewRenderer::max_frames, report ) ==
        Result::Ok );

    for ( size_t n = 0; n < report.frames * 2; ++n )
        assert( pcm[n] == 0 );

    assert( song.insertOrder( 0, { pid, 2 } ) == Result::Ok );
    assert( renderer.render( song, {}, true, false, pcm.data(), PreviewRenderer::max_frames, report ) ==
        Result::Ok );
    assert( report.frames == 51200 );
    assert( renderer.render( song, {}, true, true, pcm.data(), PreviewRenderer::max_frames, report ) ==
        Result::Unsupported );

    SampleId sid{};
    sample.id = {};
    assert( song.addSample( sample, sid ) == Result::Ok );
    inst.id = iid;
    inst.type = InstrumentType::Sample;
    inst.sample = patch;
    inst.sample.sample = sid;
    assert( song.updateInstrument( inst ) == Result::Ok );
    channel.mix.mute = false;
    assert( song.updateChannel( channel ) == Result::Ok );
    assert( renderer.render( song, pid, false, false, pcm.data(), PreviewRenderer::max_frames, report,
                resolve, &asset ) == Result::Ok );
    assert( report.master.peak_left_centidbfs > -9600 );
    inst.type = InstrumentType::Bank;
    inst.bank.bank.assign( local_bank_key );
    inst.bank.program = 1;
    assert( song.updateInstrument( inst ) == Result::Ok );
    assert( renderer.render( song, pid, false, false, pcm.data(), PreviewRenderer::max_frames, report ) ==
        Result::Ok );
    inst.bank.bank.assign( "GM" );
    assert( song.updateInstrument( inst ) == Result::Ok );
    assert( renderer.render( song, pid, false, false, pcm.data(), PreviewRenderer::max_frames, report ) ==
        Result::Unavailable );
    std::puts( "RIDDIM V2 SAMPLE/BANK/CLIP PREVIEW PASS" );
}
