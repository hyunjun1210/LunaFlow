// Optional interop test with the official @modelcontextprotocol/sdk v1 client, excluded from packages.
const {Client}=require('@modelcontextprotocol/sdk/client/index.js')
const {StdioClientTransport}=require('@modelcontextprotocol/sdk/client/stdio.js')
const assert=require('node:assert/strict')
const {spawn}=require('node:child_process')
const {once}=require('node:events')
const path=require('node:path')
const [agent,fixture]=process.argv.slice(2).map(p=>path.resolve(p))
const server=new StdioClientTransport({command:agent,args:['--mcp'],stderr:'pipe'})
const sdk=new Client({name:'LunaFlow-Integration',version:'0.2.0'})
const call=async (name,args={})=>{
  const result=await sdk.callTool({name,arguments:args})
  assert(!result.isError, result.content[0].text)
  assert.deepEqual(JSON.parse(result.content[0].text),result.structuredContent)
  return result.structuredContent
}
async function check(){
  const host=spawn(fixture,['--sdk-fixture'],{windowsHide:true,stdio:['ignore','pipe','inherit']})
  const done=once(host,'exit')
  try{
    const [ready]=await Promise.race([once(host.stdout,'data'),done])
    assert(String(ready).includes('SDK_READY'),'Start with other LunaFlow MCP sessions disabled')
    await sdk.connect(server)
    await sdk.ping()
    const names=(await sdk.listTools()).tools.map(t=>t.name)
    assert.equal(names.length,5)
    const guide=await call('lunaflow_reference',{topic:'edits'})
    assert(JSON.stringify(guide).includes('duplicate_motion'))
    const scene=await call('lunaflow_get_scene')
    assert.equal(scene.bones.length,19)
    const pose=await call('lunaflow_get_pose',{time:.5,bonePath:scene.selectedBonePath})
    assert.equal(pose.joints.length,1)
    const plan={sceneToken:scene.sceneToken,summary:'SDK test',steps:[
      {operation:'duplicate_motion',arguments:{name:'Practice'},resultRef:'copy'},
      {operation:'retime_motion',targetRef:'copy',arguments:{duration:1.5}}
    ]}
    assert.equal((await call('lunaflow_edit',{...plan,dryRun:true})).state,'validated')
    const proposal=await call('lunaflow_edit',plan)
    assert.equal(proposal.state,'pending_review')
    const result=await call('lunaflow_edit_status',{editId:proposal.editId})
    assert.equal(result.state,'rejected')
    assert.equal((await call('lunaflow_get_scene')).sceneToken,scene.sceneToken)
    await sdk.close()
    assert.equal((await done)[0],0)
    console.log('PASS official MCP SDK, stdio discovery, five tools, live scene, proposal review and rejection')
  }finally{
    await sdk.close().catch(()=>{})
    if(host.exitCode===null)host.kill()
  }
}
check().catch(err=>{console.error(err);process.exitCode=1})
