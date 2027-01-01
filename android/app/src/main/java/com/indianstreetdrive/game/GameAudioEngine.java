package com.indianstreetdrive.game;

import android.media.AudioAttributes;
import android.media.AudioFormat;
import android.media.AudioTrack;

public final class GameAudioEngine {
    private static final int SAMPLE_RATE = 44100;
    private static final int CHUNK_SAMPLES = 512;

    private Thread thread;
    private volatile boolean running = false;
    private AudioTrack track;

    public synchronized void start() {
        if (running) return;
        int minBuf = AudioTrack.getMinBufferSize(
                SAMPLE_RATE, AudioFormat.CHANNEL_OUT_MONO, AudioFormat.ENCODING_PCM_16BIT);
        int bufSize = Math.max(minBuf, CHUNK_SAMPLES * 4);
        track = new AudioTrack.Builder()
                .setAudioAttributes(new AudioAttributes.Builder()
                        .setUsage(AudioAttributes.USAGE_GAME)
                        .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION)
                        .build())
                .setAudioFormat(new AudioFormat.Builder()
                        .setEncoding(AudioFormat.ENCODING_PCM_16BIT)
                        .setSampleRate(SAMPLE_RATE)
                        .setChannelMask(AudioFormat.CHANNEL_OUT_MONO)
                        .build())
                .setBufferSizeInBytes(bufSize)
                .setTransferMode(AudioTrack.MODE_STREAM)
                .build();
        track.play();
        running = true;
        thread = new Thread(() -> {
            short[] pcm = new short[CHUNK_SAMPLES];
            while (running) {
                NativeBridge.nativeRenderAudio(pcm, CHUNK_SAMPLES, SAMPLE_RATE);
                AudioTrack t = track;
                if (t != null && t.getPlayState() == AudioTrack.PLAYSTATE_PLAYING) {
                    t.write(pcm, 0, CHUNK_SAMPLES);
                }
            }
        }, "ISD-Audio");
        thread.setPriority(Thread.MAX_PRIORITY);
        thread.start();
    }

    public synchronized void stop() {
        running = false;
        if (thread != null) {
            try {
                thread.join(250);
            } catch (InterruptedException ignored) {}
            thread = null;
        }
        if (track != null) {
            try {
                track.pause();
                track.flush();
                track.release();
            } catch (Exception ignored) {}
            track = null;
        }
    }
}
