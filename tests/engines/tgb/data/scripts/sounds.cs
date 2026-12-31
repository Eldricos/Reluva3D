// What the sounds' functions answer. short.wav lasts 0.1 seconds, long.wav 60.
$pages = 7;

new AudioDescription(Effects) { volume = 1; isLooping = 0; is3D = 0; type = 2; };
new AudioDescription(Songs) { volume = 0.5; isLooping = 1; is3D = 0; type = 5; };
new AudioDescription(Silent) { volume = 0; isLooping = 0; is3D = 0; type = 2; };
new AudioProfile(Short) { fileName = "~/data/audio/short.wav"; description = "Effects"; preload = "1"; };
new AudioProfile(Long) { filename = "ghost_hunter/data/audio/long.wav"; description = Effects; };
new AudioProfile(Song) { filename = "ghost_hunter/data/audio/short.wav"; description = Songs; };
new AudioProfile(Never) { filename = "ghost_hunter/data/audio/short.wav"; description = Silent; };
new AudioProfile(NoFile) { filename = "ghost_hunter/data/audio/none.wav"; description = Effects; };
new AudioProfile(NoKind) { filename = "ghost_hunter/data/audio/short.wav"; };

function say(%what, %answer) { echo("**" SPC %what SPC "[" @ %answer @ "]"); }
function sayPlaying(%what) {
    say(%what, alxIsPlaying($short) SPC alxIsPlaying($long) SPC alxIsPlaying($song));
}

function page1() {
    say("before it starts", alxPlay(Short));
    OpenALShutdownDriver();
    say("starts", OpenALInitDriver());
    say("fields", Short.fileName SPC Songs.volume SPC Songs.isLooping SPC Songs.type SPC Short.preload);
    say("its description", Short.description == Effects.getId());
    new AudioDescription(Plain);
    say("a plain one", Plain.volume SPC Plain.isLooping SPC Plain.is3D SPC Plain.type);
    for (%n = 0; %n < 32; %n++)
        alxSetChannelVolume(%n, 1);
    say("volumes", alxGetChannelVolume(0) SPC alxGetChannelVolume(31) SPC alxGetChannelVolume(32) SPC alxGetChannelVolume(-1));
    say("set", alxSetChannelVolume(2, 0.123456789) SPC alxGetChannelVolume(2));
    say("too much", alxSetChannelVolume(2, 1.7) SPC alxGetChannelVolume(2));
    say("too little", alxSetChannelVolume(2, -1) SPC alxGetChannelVolume(2));
    say("no channel", alxSetChannelVolume(32, 1));
    alxSetChannelVolume(2, 1);
}

function page2() {
    say("no profile", alxPlay(None) SPC alxPlay("") SPC alxPlay(Effects));
    say("no file", alxPlay(NoFile));
    say("no kind", alxPlay(NoKind));
    say("silent", alxPlay(Never));
    $short = alxPlay(Short);
    $long = alxPlay("Long");
    $song = alxPlay(Song);
    say("numbers", $short SPC $long SPC $song);
    sayPlaying("playing");
    say("others", alxIsPlaying(0) SPC alxIsPlaying("") SPC alxIsPlaying(999));
}

function page3() {
    sayPlaying("later");
    alxSetChannelVolume(2, 0);
    alxSetChannelVolume(5, 0);
    sayPlaying("silenced");
    say("an effect that can't be heard", alxPlay(Short));
}

function page4() {
    sayPlaying("still silenced");
    alxStop(0);
    alxStop(999);
    alxStop($song);
    sayPlaying("stopped");
    alxStop($song);
    $song = alxPlay(Song);
    say("a song that can't be heard", $song);
    sayPlaying("waits");
}

function page5() {
    sayPlaying("still waits");
    alxSetChannelVolume(5, 0.5);
    sayPlaying("can be heard");
}

function page6() {
    sayPlaying("has started");
    Long.delete();
    Song.delete();
    Songs.delete();
}

function page7() {
    sayPlaying("without their profiles");
    alxStopAll();
    sayPlaying("all stopped");
    alxSetChannelVolume(2, 1);
    say("again", alxPlay(Short));
    OpenALShutdownDriver();
    say("ended", alxPlay(Short) SPC alxGetChannelVolume(5));
}
