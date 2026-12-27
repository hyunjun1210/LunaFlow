# Optional connections

LunaFlow starts offline. Keyframes, posing, rig checks, particle presets, the manual and Unity integration work without a model. The application ships without a vendor key, subscription or prepaid credits.

## Use a model from the editor

1. Open **Settings > AI connections > Model API**.
2. For a hosted model choose OpenAI, Anthropic, Google Gemini or OpenRouter. Enter your own API key and an available model ID. Check your provider's prices, terms and limits first. Only use credentials authorized for this device.
3. For a local model, start Ollama or the local server in LM Studio. Use their OpenAI-compatible interface on this PC. The default ports are 11434 and 1234 respectively. Choose **Find models** or enter an installed model ID. Use a server and model with JSON Schema structured output and enough context for the scene. Key-protected local endpoints are unsupported.
4. Save the connection. Open **Assistant** in the Curves panel. Ask “Duplicate the selected motion. Name the copy ShortWave.” Press Ctrl+Enter.
5. Check the targets and values in **Review proposed edit**. Choose **Apply edit** or **Decline**. Undo with Ctrl+Z. A valid plan may still misunderstand your intent. With small models try one short instruction at a time.

The model list only contacts the selected local port. Actual requests may include your instruction, recent conversation, language, joint paths, motion and effect names, timings and selected pose. Help requests can include relevant manual excerpts. Requests do not upload the project file, texture images or mesh vertices. Names and prompts can still be sensitive.

Keys are passed to a short-lived helper process. Choose **Remember in Windows Credential Manager** only on a trusted PC. Disconnect to remove a remembered connection. A loopback destination only describes the first hop. Check the hosting application's configuration to ensure your model runs locally. Any provider or external assistant controls its own retention and billing.

## Connect a separate MCP assistant

1. In **Settings > AI connections > External MCP**, enable access on this PC in one open editor.
2. Copy the supplied TOML or JSON entry into the appropriate client configuration. Merge entries if the client already has other servers. Alternatively register the absolute path to LunaFlowAgent.exe as a stdio server with one argument, `--mcp`.
3. Reconnect the client. Try “Read the current LunaFlow selection and propose a 1.5-second copy of this animation.” Review the actual operations shown in LunaFlow. Accept or reject the proposal there.
4. Disable access when finished. Restarting LunaFlow resets MCP access. If the scene or selection changed, read the scene again before requesting another edit.

Local apps in the same Windows login session may read scene and pose data while access is on. Only enable MCP with trusted applications. A connected assistant may send that information to its own provider. MCP tools cannot access keys, run arbitrary commands or save files. The external client's configuration can contain your installation path. Keep it private.

| Tool | Purpose |
| --- | --- |
| `lunaflow_reference` | Read instructions and supported operations |
| `lunaflow_get_scene` | Get compact context and a fresh scene token |
| `lunaflow_get_pose` | Sample a joint or pose at a time in seconds |
| `lunaflow_edit` | Check a draft with dryRun or request review |
| `lunaflow_edit_status` | Check the latest proposal by edit ID |

## Troubleshooting

- If no local models appear, verify the server, port and installed model. A cloud tag in Ollama is unsupported.
- For an authorization or quota message, check account access and the model ID. Avoid repeated paid retries.
- For invalid JSON, ask for fewer steps or try a model capable of structured output. The editor will reject invalid actions.
- Check that the entire folder was extracted, including LunaFlowAgent.exe. Refresh the configured path if the application moved.
- The demo has the same editing limits when an assistant is connected.
