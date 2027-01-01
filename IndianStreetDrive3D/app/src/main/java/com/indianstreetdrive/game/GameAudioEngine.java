package com.indianstreetdrive.game;

import android.media.AudioAttributes;
import android.media.AudioFormat;
import android.media.AudioTrack;

public final class GameAudioEngine {
    private static final int SAMPLE_RATE = 44100;
    private static final int CHUNK_FRAMES = 512;

    private volatile boolean running = false;
    private Thread thread;
    private AudioTrack track;

    public synchronized void start() {
        if (running) return;
        try {
            int minBytes = AudioTrack.getMinBufferSize(
                    SAMPLE_RATE,
                    AudioFormat.CHANNEL_OUT_STEREO,
                    AudioFormat.ENCODING_PCM_16BIT);
            int bufBytes = Math.max(minBytes, CHUNK_FRAMES * 4 * 3);
            track = new AudioTrack.Builder()
                    .setAudioAttributes(new AudioAttributes.Builder()
                            .setUsage(AudioAttributes.USAGE_GAME)
                            .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION)
                            .build())
                    .setAudioFormat(new AudioFormat.Builder()
                            .setSampleRate(SAMPLE_RATE)
                            .setChannelMask(AudioFormat.CHANNEL_OUT_STEREO)
                            .setEncoding(AudioFormat.ENCODING_PCM_16BIT)
                            .build())
                    .setBufferSizeInBytes(bufBytes)
                    .setTransferMode(AudioTrack.MODE_STREAM)
                    .build();
            track.play();
            running = true;
            thread = new Thread(() -> {
                short[] pcm = new short[CHUNK_FRAMES * 2];
                while (running) {
                    NativeBridge.nativeRenderAudio(pcm, CHUNK_FRAMES, SAMPLE_RATE);
                    AudioTrack t = track;
                    if (t != null && running) {
                        t.write(pcm, 0, pcm.length);
                    }
                }
            }, "ISD-AudioThread");
            thread.setPriority(Thread.MAX_PRIORITY - 1);
            thread.start();
        } catch (Throwable ignored) {
            running = false;
        }
    }

    public synchronized void stop() {
        running = false;
        if (thread != null) {
            try { thread.join(300); } catch (InterruptedException ignored) {}
            thread = null;
        }
        if (track != null) {
            try { track.stop(); track.release(); } catch (Throwable ignored) {}
            track = null;
        }
    }
}
