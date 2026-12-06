from flask import Flask, request, Response
import pyttsx3
import numpy as np
import soundfile as sf
import io

app = Flask(__name__)
engine = pyttsx3.init()
engine.setProperty('rate', 160)

@app.route("/tts")
def tts():
    text = request.args.get("text", "Hello")

    # Save speech to memory
    buf = io.BytesIO()
    engine.save_to_file(text, "temp.wav")
    engine.runAndWait()

    # Read wav and convert to PCM 16kHz mono
    data, sr = sf.read("temp.wav", dtype='int16')
    if sr != 16000:
        data = data[::int(sr / 16000)]

    return Response(
        data.tobytes(),
        mimetype="audio/L16"
    )

if __name__ == "__main__":
    app.run(host="0.0.0.0", port=5000)
