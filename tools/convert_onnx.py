# This script is only for transforming the vit to onnx model
# And it is not used in the main requirement and should not be run again on remote servers
import torch
import timm

model = timm.create_model("vit_large_patch16_384", pretrained=True)
model.eval()

dummy_input = torch.randn(1, 3, 384, 384)  # Input example, but allows dynamic batch size

torch.onnx.export(
    model,
    dummy_input,
    "vit_large.onnx",
    input_names=["input"],
    output_names=["output"],
    opset_version=14,
    # Key modification: define dynamic dimensions
    dynamic_axes={
        "input": {0: "batch_size"},  # The 0th dimension (batch dimension) of the input is dynamic
        "output": {0: "batch_size"}  # The 0th dimension (batch dimension) of the output is dynamic
    }
)