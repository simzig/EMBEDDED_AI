import os
os.environ["TF_USE_LEGACY_KERAS"] = "1"
import numpy as np
import keras
import tensorflow as tf
from aifes import keras2aifes

model_k3 = keras.models.load_model("models/5dense-mnist-10class-finetuned.h5")

model = tf.keras.Sequential()
model.add(tf.keras.Input(shape=(784,)))
for layer in model_k3.layers:
    if isinstance(layer, keras.layers.Dense):
        model.add(tf.keras.layers.Dense(layer.units, activation=layer.get_config()["activation"]))
for layer_k3, layer in zip([l for l in model_k3.layers if isinstance(l, keras.layers.Dense)], model.layers):
    layer.set_weights(layer_k3.get_weights())
model.summary()

x = np.load("MNIST_xtest_NN_C2_16_10.npy").reshape(-1, 784).astype(np.float32)
y = np.load("MNIST_ytest_NN_C2_16_10.npy")

pred = model.predict(x[:100], verbose=0)
print("precision keras sur les 100 premieres images :", np.mean(np.argmax(pred, 1) == np.argmax(y[:100], 1)))

keras2aifes.convert_to_fnn_q7(model, "./q7/mnist_mlp", representative_data=x[:1000], target_alignment=4, byteorder="little")
print("conversion q7 terminee")
