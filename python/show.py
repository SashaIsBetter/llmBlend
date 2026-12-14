"""Open the active project in the on-demand viewer through MCP."""
from llmblend import Client

with Client() as c:
    print(c.server["serverInfo"],len(c.tools),"tools")
    print(c.call("project.inspect")["name"])
    print(c.call("viewer.control",focus=True,frame=0,playing=False,wire=False,reset_camera=True))
