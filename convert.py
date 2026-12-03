import os
os.environ["TF_USE_LEGACY_KERAS"] = "1"
import tensorflow as tf
from aifes import keras2aifes

ckpt = tf.train.load_checkpoint("models/5dense-mnist-10class-finetuned/variables/variables")

model = tf.keras.Sequential()
model.add(tf.keras.Input(shape=(784,)))
for units, act in [(512, "relu"), (256, "relu"), (128, "relu"), (64, "relu"), (10, "softmax")]:
    model.add(tf.keras.layers.Dense(units, activation=act))
for i, layer in enumerate(model.layers):
    kernel = ckpt.get_tensor(f"layer_with_weights-{i}/kernel/.ATTRIBUTES/VARIABLE_VALUE")
    bias = ckpt.get_tensor(f"layer_with_weights-{i}/bias/.ATTRIBUTES/VARIABLE_VALUE")
    layer.set_weights([kernel, bias])

keras2aifes.convert_to_fnn_f32(model, "./f32/mnist_mlp")
print("conversion f32 terminee")