import torch
import torchvision.models as models

model = models.resnet152(pretrained=True)
model.eval()
example_input = torch.randn(1,3,224,224)
traced_script_module = torch.jit.trace(model, example_input)
traced_script_module.save("resnet152_traced.pt")